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

#include "gmap_eth_dev_priv.h"

#include <amxb/amxb_be_mngr.h>
#include <amxb/amxb_connect.h>
#include <amxc/amxc_htable.h>
#include <amxc/amxc_llist.h>
#include <amxc/amxc_variant.h>
#include <amxo/amxo.h>
#include <amxo/amxo_types.h>
#include <amxp/amxp_slot.h>
#include <debug/sahtrace.h>
#include <gmap/gmap.h>
#include <gmap/gmap_devices.h>
#include <gmap/gmap_devices_flags.h>
#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <unistd.h>
#include <net/if.h>


typedef struct _gmap_eth_dev {
    amxd_dm_t* gmap_eth_dev_dm;     /** the gmap_eth_dev data model object */
    amxo_parser_t* parser;          /** the odl parser */
    amxb_bus_ctx_t* ctx;
    amxc_llist_t interfaces;
} gmap_eth_dev_t;

static gmap_eth_dev_t gmap_eth_dev;

typedef struct {
    amxc_htable_t* interface;
    amxc_llist_it_t ll_it;
} ged_interface_t;

static void gmap_eth_dev_on_delete_fd(GMAP_ETH_DEV_UNUSED const char* sig_name,
                                      const amxc_var_t* const data,
                                      GMAP_ETH_DEV_UNUSED void* const priv) {
    int fd = -1;
    if(amxc_var_type_of(data) != AMXC_VAR_ID_FD) {
        goto leave;
    }

    fd = amxc_var_dyncast(fd_t, data);
    if(fd != amxb_get_fd(gmap_eth_dev.ctx)) {
        goto leave;
    }

    SAH_TRACEZ_WARNING(ME, "Current active connection is closed");
    gmap_eth_dev.ctx = amxb_be_who_has("Devices.Device");
    gmap_client_init(gmap_eth_dev.ctx);
    if(gmap_eth_dev.ctx == NULL) {
        SAH_TRACEZ_ERROR(ME, "No connection can provide 'Devices.Device'");
    } else {
        amxo_connection_t* con = amxo_connection_get(gmap_eth_dev.parser, amxb_get_fd(gmap_eth_dev.ctx));
        (void) con;
        SAH_TRACEZ_INFO(ME, "Switched to connection uri = %s", con->uri);
    }

leave:
    return;
}

int gmap_eth_dev_init(amxd_dm_t* dm, amxo_parser_t* parser) {
    int retval = 0;
    amxo_connection_t* con = NULL;

    gmap_eth_dev.gmap_eth_dev_dm = dm;
    gmap_eth_dev.parser = parser;

    // register handler for remote-side connection closure.
    amxp_slot_connect(NULL, "connection-deleted", NULL, gmap_eth_dev_on_delete_fd, NULL);

    gmap_eth_dev.ctx = amxb_be_who_has("Devices.Device");
    if(gmap_eth_dev.ctx == NULL) {
        SAH_TRACEZ_ERROR(ME, "gMap data model not found 'Devices.Device'");
        SAH_TRACEZ_ERROR(ME, "is gmap-server running?");
        retval = -1;
        goto leave;
    }
    con = amxo_connection_get(parser, amxb_get_fd(gmap_eth_dev.ctx));
    (void) con;
    SAH_TRACEZ_INFO(ME, "Connection uri = %s", con->uri);

    gmap_client_init(gmap_eth_dev.ctx);
    amxc_llist_init(&gmap_eth_dev.interfaces);

leave:
    return retval;
}

static void gmap_eth_dev_intf_list_it_free(amxc_llist_it_t* lit) {
    ged_interface_t* intf = amxc_container_of(lit, ged_interface_t, ll_it);
    amxc_htable_clean(intf->interface, NULL);
    free(intf);
}

void gmap_eth_dev_cleanup(void) {
    amxc_llist_clean(&gmap_eth_dev.interfaces, gmap_eth_dev_intf_list_it_free);
}

amxd_dm_t* gmap_eth_dev_get_dm(void) {
    return gmap_eth_dev.gmap_eth_dev_dm;
}

amxo_parser_t* gmap_eth_dev_get_parser(void) {
    return gmap_eth_dev.parser;
}

amxb_bus_ctx_t* gmap_eth_dev_get_ctx(void) {
    return gmap_eth_dev.ctx;
}

amxc_var_t* gmap_eth_dev_get_config(void) {
    return &(gmap_eth_dev.parser->config);
}

void gmap_eth_dev_init_interfaces(void) {
    amxc_var_t ret;
    bool success = false;
    const amxc_var_t* intf_var = NULL;
    const amxc_llist_t* intf_names = NULL;

    amxc_var_init(&ret);

    /* gmap_devices_find returns a llist inside a llist containing the intf names */
    success = gmap_devices_find("self interface && (eth || wifi)", GMAP_NO_ACTIONS, &ret);
    if(success != true) {
        SAH_TRACEZ_ERROR(ME, "Unable to retrieve interfaces.");
        return;
    }


    intf_var = GETI_ARG(&ret, 0);
    intf_names = amxc_var_constcast(amxc_llist_t, intf_var);

    amxc_llist_for_each(it, intf_names) {
        const char* intf_name = amxc_var_constcast(cstring_t, amxc_var_from_llist_it(it));
        amxc_var_t* dev = gmap_device_get(intf_name,
                                          GMAP_INCLUDE_LINKS |
                                          GMAP_NO_ACTIONS |
                                          GMAP_INCLUDE_ALTERNATIVES);
        amxc_var_t* var_intf = amxc_var_get_index(dev, 0, AMXC_VAR_FLAG_COPY);
        amxc_htable_t* intf = amxc_var_dyncast(amxc_htable_t, var_intf);

        ged_interface_t* ged_intf = (ged_interface_t*) calloc(1, sizeof(ged_interface_t));
        ged_intf->interface = intf;
        SAH_TRACEZ_INFO(ME, "adding  intf %s to interfaces list\n", intf_name);
        amxc_llist_append(gmap_eth_dev_get_interfaces(), &(ged_intf->ll_it));
        amxc_var_clean(var_intf);
    }
}

amxc_llist_t* gmap_eth_dev_get_interfaces(void) {
    return &gmap_eth_dev.interfaces;
}

// TODO: return to original implementation once netdev is implemented
const amxc_htable_t* gmap_eth_dev_get_interface(uint32_t index) {
    const ged_interface_t* ged_intf = NULL;
    const amxc_htable_t* intf = NULL;
    amxc_htable_it_t* hit_key = NULL;
    amxc_var_t* intf_var = NULL;
    cstring_t key = NULL;
    uint32_t intf_index = 0;

    amxc_llist_for_each(it, &gmap_eth_dev.interfaces) {
        ged_intf = amxc_container_of(it, ged_interface_t, ll_it);
        intf = ged_intf->interface;

        hit_key = amxc_htable_get(intf, "Key");
        if(!hit_key) {
            intf = NULL;
            break;
        }

        intf_var = amxc_var_from_htable_it(hit_key);
        if(!intf_var) {
            intf = NULL;
            break;
        }

        key = amxc_var_dyncast(cstring_t, intf_var);
        intf_index = if_nametoindex(key);
        if(index == intf_index) {
            break;
        }

        intf = NULL;
    }

    free(key);
    return intf;
}
