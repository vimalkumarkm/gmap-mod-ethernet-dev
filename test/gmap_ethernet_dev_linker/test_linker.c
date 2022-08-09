/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2022 SoftAtHome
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

#include <stdarg.h> // needed for cmocka
#include <setjmp.h> // needed for cmocka
#include <unistd.h> // needed for cmocka
#include <cmocka.h>

 #include <fcntl.h>
#include "gmap_eth_dev_priv.h"
#include "gmap_eth_dev_linker.h"
#include <yajl/yajl_gen.h> // required by amxj/amxj_variant.h
#include "amxj/amxj_variant.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include <string.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "test_linker.h"

static gmap_eth_dev_linker_t* s_create_linker(gmap_query_t* query) {
    gmap_eth_dev_linker_t* linker = NULL;
    expect_string(__wrap_gmap_query_open_ext, expression, "self interface && (eth || wifi) && .NetDevIndex != 0");
    will_return(__wrap_gmap_query_open_ext, query);
    gmap_eth_dev_linker_new(&linker);
    return linker;
}

void test_gmap_eth_dev_linker_link__port_exists(UNUSED void** state) {
    // GIVEN a linker, a device, and a port
    const char* device_key = "mydev";
    amxc_var_t* port = test_util_create_port("myport", NULL);
    gmap_query_t query = {0};
    gmap_eth_dev_linker_t* linker = s_create_linker(&query);

    // EXPECT the device to be linked to the port in gmap
    expect_string(__wrap_gmap_devices_setLink, upper, "myport");
    expect_string(__wrap_gmap_devices_setLink, lower, device_key);
    expect_string(__wrap_gmap_devices_setLink, type, "ethernet");

    // WHEN linking the device with the port
    gmap_eth_dev_linker_link(linker, port, 1, device_key);

    amxc_var_delete(&port);
    expect_value(__wrap_gmap_query_close, query, &query);
    gmap_eth_dev_linker_delete(&linker);
}

void test_gmap_eth_dev_linker_link__before_and_after_port_appears(UNUSED void** state) {
    // GIVEN a linker, a device, and no ports in gmap, but we already have its netdevidx
    const char* device_key = "mydev";
    amxc_var_t* gmap_port = NULL;
    uint32_t port_netdev_idx = 123;
    gmap_query_t query = {0};
    gmap_eth_dev_linker_t* linker = s_create_linker(&query);

    // WHEN linking the device with the port
    gmap_eth_dev_linker_link(linker, gmap_port, port_netdev_idx, device_key);

    // THEN nothing happens at this point (i.e. no call to gmap)

    // EXPECT the device to be linked to the port in gmap
    expect_string(__wrap_gmap_devices_setLink, upper, "latePort");
    expect_string(__wrap_gmap_devices_setLink, lower, device_key);
    expect_string(__wrap_gmap_devices_setLink, type, "wifi");

    // WHEN the port appears and linking again
    gmap_port = test_util_create_port("latePort", "");
    gmap_eth_dev_linker_link(linker, gmap_port, port_netdev_idx, device_key);

    expect_value(__wrap_gmap_query_close, query, &query);
    gmap_eth_dev_linker_delete(&linker);
    amxc_var_delete(&gmap_port);
}

void test_gmap_eth_dev_linker_link__automatic_late_link(UNUSED void** state) {
    // GIVEN a linker, a device, and no ports in gmap, but we already have its netdevidx
    const char* device_key = "mydev";
    amxc_var_t* gmap_port = NULL;
    uint32_t port_netdev_idx = 123;
    gmap_query_t query = {0};
    gmap_eth_dev_linker_t* linker = s_create_linker(&query);

    // WHEN linking the device with the port
    gmap_eth_dev_linker_link(linker, gmap_port, port_netdev_idx, device_key);

    // THEN nothing happens at this point (i.e. no call to gmap)

    // EXPECT the device to be linked to the port in gmap
    expect_string(__wrap_gmap_devices_setLink, upper, "portAppearingLateInGmap");
    expect_string(__wrap_gmap_devices_setLink, lower, device_key);
    expect_string(__wrap_gmap_devices_setLink, type, "wifi");

    // WHEN gmap reports that the port exists now
    gmap_port = test_util_create_port("portAppearingLateInGmap", "11:22:33:44:55:66");
    amxc_var_add_key(uint32_t, gmap_port, "NetDevIndex", port_netdev_idx);
    query.fn(&query, "portAppearingLateInGmap", gmap_port, gmap_query_expression_start_matching);

    expect_value(__wrap_gmap_query_close, query, &query);
    gmap_eth_dev_linker_delete(&linker);
    amxc_var_delete(&gmap_port);
}

void test_gmap_eth_dev_linker_unlink__pending(UNUSED void** state) {
    // GIVEN a linker, no gmap port, and a linker with a pending link
    const char* device_key = "mydev";
    amxc_var_t* gmap_port = NULL;
    uint32_t port_netdev_idx = 123;
    gmap_query_t query = {0};
    gmap_eth_dev_linker_t* linker = s_create_linker(&query);
    gmap_eth_dev_linker_link(linker, gmap_port, port_netdev_idx, device_key);

    // WHEN unlinking
    gmap_eth_dev_linker_unlink(linker, gmap_port, port_netdev_idx, device_key);

    // THEN no link is made when gmap reports that the port exists now
    gmap_port = test_util_create_port("portAppearingLateInGmap", "11:22:33:44:55:66");
    amxc_var_add_key(uint32_t, gmap_port, "NetDevIndex", port_netdev_idx);
    query.fn(&query, "portAppearingLateInGmap", gmap_port, gmap_query_expression_start_matching);

    expect_value(__wrap_gmap_query_close, query, &query);
    gmap_eth_dev_linker_delete(&linker);
    amxc_var_delete(&gmap_port);
}

void test_gmap_eth_dev_linker_unlink__was_linked(UNUSED void** state) {
    // GIVEN a linker, a linked gmap port, and a linker
    const char* device_key = "mydevForUnlinking";
    amxc_var_t* gmap_port = test_util_create_port("myport", NULL);
    uint32_t port_netdev_idx = 123;
    gmap_query_t query = {0};
    gmap_eth_dev_linker_t* linker = s_create_linker(&query);
    expect_string(__wrap_gmap_devices_setLink, upper, "myport");
    expect_string(__wrap_gmap_devices_setLink, lower, device_key);
    expect_string(__wrap_gmap_devices_setLink, type, "ethernet");
    gmap_eth_dev_linker_link(linker, gmap_port, port_netdev_idx, device_key);

    // EXPECT a gmap unlink to happen
    expect_string(__wrap_gmap_devices_unlink, upper, "myport");
    expect_string(__wrap_gmap_devices_unlink, lower, device_key);

    // WHEN unlinking
    gmap_eth_dev_linker_unlink(linker, gmap_port, port_netdev_idx, device_key);

    expect_value(__wrap_gmap_query_close, query, &query);
    gmap_eth_dev_linker_delete(&linker);
    amxc_var_delete(&gmap_port);
}
