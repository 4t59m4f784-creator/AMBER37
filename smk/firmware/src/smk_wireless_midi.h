/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef SMK_WIRELESS_MIDI_H
#define SMK_WIRELESS_MIDI_H

#include <stdbool.h>
#include <stdint.h>
#include "smk_rtp_midi.h"

enum { SMK_RADIO_QUEUE = 32, SMK_RADIO_POLL_BUDGET = 8 };
enum { SMK_RTP_BASE_PORT = 5004 };

typedef struct {
    uint8_t status, first, second;
} SmkMidiPacket;

typedef bool (*SmkMidiSink)(void *context, SmkMidiPacket packet);
typedef struct {
    SmkMidiPacket pending[SMK_RADIO_QUEUE];
    uint8_t head, count, reset_step;
    uint16_t used_channels, reset_channels;
} SmkMidiQueue;

typedef void (*SmkRadioReceive)(void *context, uint32_t ip, uint16_t port,
                                const uint8_t *packet, size_t size);

typedef struct {
    bool (*udp_open)(void *context, uint16_t port, SmkRadioReceive receive, void *receiver);
    void (*udp_close)(void *context, uint16_t port);
    bool (*udp_send)(void *context, uint16_t local_port, SmkRtpPeer remote,
                     const uint8_t *packet, size_t size);
    SmkMidiSink ble_send;
    void *context;
} SmkRadioTransport;

struct SmkWirelessMidi;
typedef struct {
    struct SmkWirelessMidi *wireless;
    unsigned port;
} SmkRtpReceiver;

typedef struct SmkWirelessMidi {
    SmkRadioTransport transport;
    SmkRtpMidi rtp;
    SmkRtpReceiver receivers[2];
    SmkMidiQueue network, bluetooth;
    uint64_t milliseconds;
    uint32_t boot_identity;
    bool wifi_up, ble_up, network_send_ok;
} SmkWirelessMidi;

static inline void smk_midi_queue_clear(SmkMidiQueue *queue)
{
    queue->head = queue->count = queue->reset_step = 0;
    queue->reset_channels = queue->used_channels = 0;
}

static inline void smk_midi_queue_flush(SmkMidiQueue *queue)
{
    queue->head = queue->count = queue->reset_step = 0;
    queue->reset_channels = queue->used_channels;
}

static inline unsigned smk_midi_queue_index(const SmkMidiQueue *queue, unsigned offset)
{
    return (queue->head + offset) % SMK_RADIO_QUEUE;
}

static inline bool smk_midi_is_release(SmkMidiPacket packet)
{
    const unsigned kind = packet.status & 0xf0u;
    return kind == 0x80 || (kind == 0x90 && !packet.second) ||
           (kind == 0xb0 && ((packet.first == 64 && packet.second < 64) ||
                            packet.first == 120 || packet.first == 123));
}

static inline void smk_midi_queue_push(SmkMidiQueue *queue, SmkMidiPacket packet)
{
    if (queue->reset_channels)
        return;
    /* Reserve room for releases. The producer already coalesces absolute
     * controls and preserves the order and deltas of relative controls. */
    if (!smk_midi_is_release(packet) && queue->count >= SMK_RADIO_QUEUE - 8u) {
        /* Controller deltas and note onsets are dispensable under pressure.
         * Recover from a dropped onset that belongs to a retransmitted note. */
        if ((packet.status & 0xf0u) == 0x90)
            smk_midi_queue_flush(queue);
        return;
    }
    if (queue->count == SMK_RADIO_QUEUE) {
        smk_midi_queue_flush(queue);
        return;
    }
    queue->pending[smk_midi_queue_index(queue,queue->count)] = packet;
    queue->count++;
}

static inline void smk_midi_queue_drain(SmkMidiQueue *queue, SmkMidiSink send, void *context)
{
    /* An overflow discards untransmitted events and releases the channels
     * actually heard by this destination. Other destinations keep playing. */
    for (unsigned budget=0; budget<SMK_RADIO_POLL_BUDGET; ++budget) {
        if (queue->reset_channels) {
            unsigned channel=0;
            while (!(queue->reset_channels & (1u<<channel))) ++channel;
            static const uint8_t reset_cc[]={64,123,120,1};
            const bool bend=queue->reset_step==4;
            SmkMidiPacket packet={(uint8_t)((bend ? 0xe0u : 0xb0u)|channel),
                                  bend ? 0 : reset_cc[queue->reset_step],
                                  bend ? 64 : 0};
            if (!send(context,packet)) return;
            if (++queue->reset_step==5) {
                queue->reset_step=0;
                queue->reset_channels&=(uint16_t)~(1u<<channel);
                queue->used_channels&=(uint16_t)~(1u<<channel);
            }
        } else if (queue->count) {
            const SmkMidiPacket packet=queue->pending[queue->head];
            if (!send(context,packet)) return;
            queue->used_channels|=(uint16_t)(1u<<(packet.status&15u));
            queue->head=smk_midi_queue_index(queue,1);
            queue->count--;
        } else {
            return;
        }
    }
}

static inline void smk_wireless_udp_send(void *context,unsigned socket,SmkRtpPeer peer,
                                        const uint8_t *packet,size_t size)
{
    SmkWirelessMidi *wireless=context;
    wireless->network_send_ok=wireless->transport.udp_send(wireless->transport.context,
                                                          SMK_RTP_BASE_PORT+socket,peer,packet,size);
}

static inline void smk_wireless_udp_receive(void *context,uint32_t ip,uint16_t port,
                                           const uint8_t *packet,size_t size)
{
    SmkRtpReceiver *receiver=context;
    SmkWirelessMidi *wireless=receiver->wireless;
    const bool was_connected=wireless->rtp.connected;
    if (!wireless->wifi_up) return;
    smk_rtp_receive(&wireless->rtp,receiver->port,(SmkRtpPeer){ip,port},packet,size,
                    (uint32_t)wireless->milliseconds,wireless->milliseconds*10u);
    if (wireless->rtp.connected!=was_connected)
        smk_midi_queue_clear(&wireless->network);
}

static inline bool smk_wireless_rtp_send(void *context, SmkMidiPacket packet)
{
    SmkWirelessMidi *wireless=context;
    smk_rtp_message(&wireless->rtp,packet.status,packet.first,packet.second,
                    wireless->milliseconds*10u);
    /* A datagram rejected by the local radio driver never went on the wire.
     * Retain the sequence number and event for the next service pass. */
    if (!wireless->network_send_ok) --wireless->rtp.sequence;
    return wireless->network_send_ok;
}

static inline void smk_wireless_init(SmkWirelessMidi *wireless,SmkRadioTransport transport,
                                    uint32_t identity)
{
    *wireless=(SmkWirelessMidi){.transport=transport,.boot_identity=identity};
    wireless->receivers[0]=(SmkRtpReceiver){wireless,0};
    wireless->receivers[1]=(SmkRtpReceiver){wireless,1};
}

static inline bool smk_wireless_wifi(SmkWirelessMidi *wireless,bool up)
{
    SmkRadioTransport *transport=&wireless->transport;
    if (up==wireless->wifi_up) return true;
    if (!up) {
        if (wireless->rtp.connected) {
            smk_midi_queue_flush(&wireless->network);
            smk_midi_queue_drain(&wireless->network,smk_wireless_rtp_send,wireless);
        }
        smk_rtp_stop(&wireless->rtp);
        transport->udp_close(transport->context,SMK_RTP_BASE_PORT);
        transport->udp_close(transport->context,SMK_RTP_BASE_PORT+1);
        smk_midi_queue_clear(&wireless->network);
        wireless->wifi_up=false;
        return true;
    }
    if (!transport->udp_open(transport->context,SMK_RTP_BASE_PORT,smk_wireless_udp_receive,
                             &wireless->receivers[0])) return false;
    if (!transport->udp_open(transport->context,SMK_RTP_BASE_PORT+1,smk_wireless_udp_receive,
                             &wireless->receivers[1])) {
        transport->udp_close(transport->context,SMK_RTP_BASE_PORT);
        return false;
    }
    wireless->rtp=(SmkRtpMidi){.send=smk_wireless_udp_send,.context=wireless,
                              .identity=wireless->boot_identity};
    wireless->wifi_up=true;
    return true;
}

/* Driver reports a listening BLE peer, rather than only the radio state. */
static inline void smk_wireless_ble(SmkWirelessMidi *wireless,bool up)
{
    if (wireless->ble_up!=up)
        smk_midi_queue_clear(&wireless->bluetooth);
    wireless->ble_up=up;
}

static inline void smk_wireless_controller_event(SmkWirelessMidi *wireless,SmkMidiPacket packet)
{
    if (wireless->rtp.connected)
        smk_midi_queue_push(&wireless->network,packet);
    if (wireless->ble_up)
        smk_midi_queue_push(&wireless->bluetooth,packet);
}

static inline void smk_wireless_poll(SmkWirelessMidi *wireless,uint64_t milliseconds)
{
    wireless->milliseconds=milliseconds;
    if (wireless->wifi_up) {
        const bool was_connected=wireless->rtp.connected;
        smk_rtp_poll(&wireless->rtp,(uint32_t)milliseconds);
        if (wireless->rtp.connected)
            smk_midi_queue_drain(&wireless->network,smk_wireless_rtp_send,wireless);
        else if (was_connected)
            smk_midi_queue_clear(&wireless->network);
    }
    if (wireless->ble_up)
        smk_midi_queue_drain(&wireless->bluetooth,wireless->transport.ble_send,
                             wireless->transport.context);
}

#endif
