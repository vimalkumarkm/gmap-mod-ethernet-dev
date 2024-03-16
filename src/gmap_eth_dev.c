/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2021 SoftAtHome
**
** Redistribution and use in source and binary forms, with or
** without modification, are permitted provided that the following
** conditions are met:
**
** 1. Redistributions of source code must retain the above copyright
** notice, this list of conditions and the following disclaimer.
**
** 2. Redistributions in binary form must reproduce the above
** copyright notice, this list of conditions and the following
** disclaimer in the documentation and/or other materials provided
** with the distribution.
**
** Subject to the terms and conditions of this license, each
** copyright holder and contributor hereby grants to those receiving
** rights under this license a perpetual, worldwide, non-exclusive,
** no-charge, royalty-free, irrevocable (except for failure to
** satisfy the conditions of this license) patent license to make,
** have made, use, offer to sell, sell, import, and otherwise
** transfer this software, where such license applies only to those
** patent claims, already acquired or hereafter acquired, licensable
** by such copyright holder or contributor that are necessarily
** infringed by:
**
** (a) their Contribution(s) (the licensed copyrights of copyright
** holders and non-copyrightable additions of contributors, in
** source or binary form) alone; or
**
** (b) combination of their Contribution(s) with the work of
** authorship to which such Contribution(s) was added by such
** copyright holder or contributor, if, at the time the Contribution
** is added, such addition causes such combination to be necessarily
** infringed. The patent license shall not apply to any other
** combinations which include the Contribution.
**
** Except as expressly stated above, no rights or licenses from any
** copyright holder or contributor is granted under this license,
** whether expressly, by implication, estoppel or otherwise.
**
** DISCLAIMER
**
** THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND
** CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
** INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
** MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
** DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS OR
** CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
** SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
** LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF
** USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED
** AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT
** LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN
** ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
** POSSIBILITY OF SUCH DAMAGE.
**
****************************************************************************/

#include "gmap_eth_dev.h"
#include "gmap_eth_dev_bridgetable.h"
#include "gmap_eth_dev_dhcp_reader.h"
#include "gmap_eth_dev_dhcp.h"
#include "gmap_eth_dev_neighbors.h"
#include "gmap_eth_dev_discoping.h"
#include "gmap_eth_dev_includes.h"
#include "gmap_eth_dev_util.h"

#include <amxb/amxb_be_mngr.h>
#include <amxb/amxb_connect.h>
#include <amxb/amxb_types.h>
#include <amxc/amxc_htable.h>
#include <amxc/amxc_llist.h>
#include <amxc/amxc_variant.h>
#include <amxc/amxc_macros.h>
#include <amxd/amxd_path.h>
#include <amxo/amxo.h>
#include <amxo/amxo_types.h>
#include <amxp/amxp_slot.h>
#include <debug/sahtrace.h>
#include <debug/sahtrace_macros.h>
#include <gmap/gmap.h>
#include <gmap/gmap_devices.h>
#include <gmap/gmap_devices_flags.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <string.h>

typedef struct {
    amxd_dm_t* gmap_eth_dev_dm;     /** the gmap_eth_dev data model object */
    amxo_parser_t* parser;          /** the odl parser */
    amxb_bus_ctx_t* ctx_dhcp;
    amxb_bus_ctx_t* ctx_netdev;
    gmap_eth_dev_bridgesseen_t* bridgesseen;
    gmap_eth_dev_bridgetable_t* bridgetable;
    gmap_eth_dev_dhcp_reader_t* dhcp;
    gmap_eth_dev_neighbors_t* neighbors;
    gmap_eth_dev_discoping_t* discoping;
} gmap_eth_dev_t;

static gmap_eth_dev_t gmap_eth_dev;

void gmap_eth_dev_init_after_bridges(void) {
    when_null_trace(gmap_eth_dev.ctx_dhcp, exit, ERROR, "Init after bridges before gmap_eth_dev_init");
    when_false_trace(gmap_eth_dev.dhcp == NULL, exit, ERROR, "Double init after bridges");
    gmap_eth_dev_dhcp_reader_new(&gmap_eth_dev.dhcp, gmap_eth_dev.discoping);
    gmap_eth_dev_neighbors_new(&gmap_eth_dev.neighbors, gmap_eth_dev.discoping);
    gmap_eth_dev_bridgetable_new(&gmap_eth_dev.bridgetable, gmap_eth_dev.discoping);
exit:
    return;
}

int gmap_eth_dev_init(amxd_dm_t* dm, amxo_parser_t* parser) {
    int retval = -1;
    amxb_bus_ctx_t* ctx_gmap = NULL;

    SAH_TRACEZ_INFO(ME, "Starting gmap-mod-ethernet-dev");

    when_false_trace(gmap_eth_dev.ctx_dhcp == NULL, leave, ERROR, "Double init");

    /* We use a bus context per component (one for gmap, one for dhcp, one for netdev) to avoid
     * the following scenario during boot:
     *  1. gmap-server starts and connects to PCB bus
     *  2. gmap-server connects to ubus
     *  3. NetDev starts and connects to PCB bus
     *  4. NetDev connects to ubus
     *  5. DHCPv4 starts and connects to PCB bus
     *  6. gmap-mod-ethernet-dev sees all its dependencies are available over a bus, i.e. it
     *     stops waiting for `requires "DHCPv4Server.";` etc in its .odl file
     *  7. gmap-mod-ethernet-dev performs amxb_be_who_has("Devices.Device"); and receives
     *     the bus context (amxb_bus_ctx_t) for ubus
     *  8. gmap-mod-ethernet-dev uses this bus context to talk to DHCPv4
     *  9. failure since DHCPv4 is currently not available over ubus
     * 10. DHCPv4 connects to ubus
     */
    ctx_gmap = amxb_be_who_has("Devices.Device.");
    when_null_trace(ctx_gmap, leave, ERROR, "gMap data model not found 'Devices.Device' "
                    "is gmap-server running?");


    /* HACK / workaround
     *
     * sometimes amxb_be_who_has("DHCPv4Server.") returns NULL. At that moment, there is an error log
     *   gmap-mod-ethernet-dev[3061406976]: pcb     - [x]Timeout (socket 14 - request id 5) - no reply available - (pcb_waitForReply@core/pcb_main.c:1987)
     * This normally causes initialization of gmap-mod-ethernet-dev to fail here.
     * So to avoid that, retry a number of times first.
     * To be replaced by a simple amxb_be_who_has() when that works reliable again.
     */
    gmap_eth_dev.ctx_dhcp = gmap_eth_dev_util_who_has_with_retries(GMAP_DHCPV4SERVER_PATH, 10);


    when_null_trace(gmap_eth_dev.ctx_dhcp, leave, ERROR, "data model not found '" GMAP_DHCPV4SERVER_PATH "' "
                    "is dhcpv4-manager running?");
    gmap_eth_dev.ctx_netdev = amxb_be_who_has("NetDev.Link.");
    when_null_trace(gmap_eth_dev.ctx_dhcp, leave, ERROR, "data model not found 'NetDev.Link' "
                    "is netdev-plugin running?");

    gmap_eth_dev.gmap_eth_dev_dm = dm;
    gmap_eth_dev.parser = parser;

    gmap_client_init(ctx_gmap);
    gmap_eth_dev_discoping_new(&gmap_eth_dev.discoping, parser);
    // In case of no bridges configured to wait for, we still want the rest to continue:
    gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(gmap_eth_dev_discoping_bridgesseen(gmap_eth_dev.discoping));

    retval = 0;

leave:
    return retval;
}

void gmap_eth_dev_cleanup(void) {
    gmap_eth_dev_bridgetable_delete(&gmap_eth_dev.bridgetable);
    gmap_eth_dev_dhcp_reader_delete(&gmap_eth_dev.dhcp);
    gmap_eth_dev_neighbors_delete(&gmap_eth_dev.neighbors);
    gmap_eth_dev_discoping_delete(&gmap_eth_dev.discoping);
    gmap_eth_dev.ctx_netdev = NULL;
    gmap_eth_dev.ctx_dhcp = NULL;
    gmap_eth_dev.gmap_eth_dev_dm = NULL;
    gmap_eth_dev.parser = NULL;
}

amxb_bus_ctx_t* gmap_eth_dev_get_ctx_dhcp(void) {
    return gmap_eth_dev.ctx_dhcp;
}

amxb_bus_ctx_t* gmap_eth_dev_get_ctx_netdev(void) {
    return gmap_eth_dev.ctx_netdev;
}
