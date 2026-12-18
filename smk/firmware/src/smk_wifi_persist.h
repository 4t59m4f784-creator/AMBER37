/* SPDX-License-Identifier: GPL-3.0-only */
/* Credential records in the existing MIDI-map sector tails. The first record
 * is readable by WM4. A torn write leaves the next record available. */
enum {
    NATIVE_WIFI_STORE_OFFSET=2048u,
    NATIVE_WIFI_RECORD_SIZE=8u+PLAT_WIFI_STORE_SIZE,
    NATIVE_WIFI_RECORDS=(4096u-NATIVE_WIFI_STORE_OFFSET)/NATIVE_WIFI_RECORD_SIZE
};
#define NATIVE_WIFI_STORE_TAG 0x31464957u
_Static_assert(NATIVE_WIFI_RECORDS>=2,"Wi-Fi store needs a spare record");

static unsigned native_wifi_map_slot;
static bool native_wifi_stored, native_wifi_read_error;

/* Keep the device-specific generated password. Migrate only the old
 * automatic SSID. A custom name belongs to the user. */
static void amber_ap_name(struct wn_store *s){
    if(s->ap.ssid_len){
        if(s->ap.ssid_len!=13u || memcmp(s->ap.ssid,"SMKSYNTH-",9))return;
        for(unsigned i=9;i<13;i++){
            unsigned v=s->ap.ssid[i];
            if(!((v>='0' && v<='9') || (v>='A' && v<='F')))return;
        }
    }
    memset(s->ap.ssid,0,sizeof s->ap.ssid);
    memcpy(s->ap.ssid,"AMBER37",7);
    s->ap.ssid_len=7;
}

static bool native_wifi_record_valid(const uint32_t header[2],
                                     const uint8_t bytes[PLAT_WIFI_STORE_SIZE],
                                     struct wn_store *store)
{
    bool valid=header[0]==NATIVE_WIFI_STORE_TAG && header[1]==crc32(bytes,PLAT_WIFI_STORE_SIZE) &&
           wn_load(store,bytes) && store->ap.set==2u && store->ap.ssid_len;
    if(valid)amber_ap_name(store);
    return valid;
}

static bool native_wifi_load_slot(unsigned slot)
{
    if (!flash_ok) return false;
    for (unsigned i=0;i<NATIVE_WIFI_RECORDS;i++) {
        const uint32_t at=MIDI_MAP_AT+slot*4096u+NATIVE_WIFI_STORE_OFFSET+i*NATIVE_WIFI_RECORD_SIZE;
        uint32_t header[2];
        uint8_t bytes[PLAT_WIFI_STORE_SIZE];
        struct wn_store stored;
        if (st_read(at,header,sizeof header)) {
            native_wifi_read_error=true;
            continue;
        }
        if (header[0]!=NATIVE_WIFI_STORE_TAG) continue;
        if (st_read(at+sizeof header,bytes,sizeof bytes)) {
            native_wifi_read_error=true;
            continue;
        }
        if (native_wifi_record_valid(header,bytes,&stored)) {
            native_wifi_store=stored;
            return true;
        }
    }
    return false;
}

static void native_wifi_restore(unsigned slot)
{
    native_wifi_map_slot=slot;
    native_wifi_read_error=false;
    native_wifi_stored=native_wifi_load_slot(slot) || native_wifi_load_slot(slot^1u);
}

static bool native_wifi_save_record(unsigned slot)
{
    /* The boot-restored store is valid before the radio binds its wn_st pointer.
     * Settings and MIDI-map saves also run with both radios switched off. */
    const struct wn_store *config=&native_wifi_store;
    uint32_t free_at=0;
    uint8_t payload[PLAT_WIFI_STORE_SIZE], bytes[PLAT_WIFI_STORE_SIZE];
    struct wn_store stored;
    if (!flash_ok || config->ap.set!=2u || !config->ap.ssid_len || !wn_gen_ok(config->ap.pmk)) return false;
    for (unsigned i=0;i<NATIVE_WIFI_RECORDS;i++) {
        const uint32_t at=MIDI_MAP_AT+slot*4096u+NATIVE_WIFI_STORE_OFFSET+i*NATIVE_WIFI_RECORD_SIZE;
        uint32_t header[2];
        if (st_read(at,header,sizeof header) || st_read(at+sizeof header,bytes,sizeof bytes)) return false;
        if (native_wifi_record_valid(header,bytes,&stored)) {
            return stored.ap.ssid_len==config->ap.ssid_len &&
                   !memcmp(stored.ap.ssid,config->ap.ssid,config->ap.ssid_len) &&
                   !memcmp(stored.ap.pmk,config->ap.pmk,WN_AP_GEN_LEN);
        }
        if (!free_at && header[0]==0xffffffffu && header[1]==0xffffffffu) {
            unsigned n=0;
            while (n<sizeof bytes && bytes[n]==0xffu) n++;
            if (n==sizeof bytes) free_at=at;
        }
    }
    if (!free_at) return false;
    wn_save(config,payload);
    const uint32_t header[2]={NATIVE_WIFI_STORE_TAG,crc32(payload,sizeof payload)};
    uint32_t verify[2];
    return !fl_write(free_at+sizeof header,payload,sizeof payload) &&
           !fl_write(free_at,(const uint8_t *)header,sizeof header) &&
           !st_read(free_at,verify,sizeof verify) && !memcmp(verify,header,sizeof header) &&
           !st_read(free_at+sizeof header,bytes,sizeof bytes) && !memcmp(bytes,payload,sizeof payload);
}

static bool native_wifi_provision(void)
{
    if (native_wifi_stored) return true;
    if (!flash_ok || native_wifi_read_error) return false;

    /* The radio's generated password stays in RAM on a failed write.
     * Start advertising only after a read-back confirms persistence. */
    plat_wifi_ap_default_key(0);
    native_wifi_stored=native_wifi_save_record(native_wifi_map_slot) ||
                       native_wifi_save_record(native_wifi_map_slot^1u);
    return native_wifi_stored;
}
