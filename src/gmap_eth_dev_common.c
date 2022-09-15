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
#include "gmap_eth_dev_netdev.h"
#include "gmap_eth_dev_dhcp.h"

#include <amxb/amxb_be_mngr.h>
#include <amxb/amxb_connect.h>
#include <amxc/amxc_htable.h>
#include <amxc/amxc_llist.h>
#include <amxc/amxc_variant.h>
#include <amxc/amxc_macros.h>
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


typedef struct _gmap_eth_dev {
    amxd_dm_t* gmap_eth_dev_dm;     /** the gmap_eth_dev data model object */
    amxo_parser_t* parser;          /** the odl parser */
    amxb_bus_ctx_t* ctx;
    gmap_eth_dev_netdev_t* netdev;
} gmap_eth_dev_t;

static gmap_eth_dev_t gmap_eth_dev;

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

    gmap_dhcp_init();

    gmap_eth_dev_netdev_new(&gmap_eth_dev.netdev);

leave:
    return retval;
}

void gmap_eth_dev_cleanup(void) {
    gmap_eth_dev_netdev_delete(&gmap_eth_dev.netdev);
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

static char* s_netdev_index_to_gmap_key(uint32_t netdev_index) {
    amxc_var_t ret;
    bool ok = false;
    int snprintf_ret = -1;
    char query[64] = {0};
    const char* key_const = NULL;
    char* key = NULL;
    amxc_var_init(&ret);

    when_false(netdev_index != 0, exit);

    snprintf_ret = snprintf(query, sizeof(query), "self interface && (eth || wifi) && .NetDevIndex == %" PRIu32, netdev_index);
    ok = snprintf_ret >= 0 && snprintf_ret < (int) sizeof(query);
    when_false_trace(ok, exit, ERROR, "Error formatting query");

    ok = gmap_devices_find(query, GMAP_NO_ACTIONS, &ret);
    when_false_trace(ok, exit, ERROR, "Gmap function invocation failed");

    key_const = amxc_var_constcast(cstring_t, GETI_ARG(GETI_ARG(&ret, 0), 0));
    when_null(key_const, exit);
    key = strdup(key_const);

exit:
    amxc_var_clean(&ret);
    return key;
}

amxc_var_t* gmap_eth_dev_get_interface(uint32_t index) {
    char* key = NULL;
    amxc_var_t* devlist = NULL;
    amxc_var_t* dev_params_var = NULL;
    when_false_trace(index > 0, exit, ERROR, "Invalid netdevidx %" PRIu32, index)

    key = s_netdev_index_to_gmap_key(index);
    if(key == NULL) {
        return NULL;
    }

    devlist = gmap_device_get(key,
                              GMAP_INCLUDE_LINKS |
                              GMAP_NO_ACTIONS |
                              GMAP_INCLUDE_ALTERNATIVES);
    when_null_trace(devlist, exit, ERROR, "Error retrieving device fields. netdevidx=%" PRIu32, index)

    dev_params_var = amxc_var_get_index(devlist, 0, AMXC_VAR_FLAG_COPY);

exit:
    amxc_var_delete(&devlist);
    free(key);
    return dev_params_var;
}
