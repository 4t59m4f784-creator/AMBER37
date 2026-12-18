/* SPDX-License-Identifier: GPL-3.0-only
 * The choice lasts one boot. No store or remote toggle.
 * Keep the R62 combination and the diagnostic-only choices. */
#pragma once
static unsigned amber_dual_keys(unsigned keys)
{
    unsigned arp=1u<<BTN_ARP;
    unsigned arrows=(1u<<BTN_LEFT)|(1u<<BTN_RIGHT);
    return keys==arp || keys==(arrows|arp);
}
static unsigned amber_boot_held;
static void amber_consume_boot(unsigned held,unsigned *pressed,unsigned *released)
{
    unsigned blocked=amber_boot_held;
    *pressed&=~blocked;
    *released&=~blocked;
    amber_boot_held=blocked & held;
}
