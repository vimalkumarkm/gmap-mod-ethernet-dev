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
#include "gmap_eth_dev_netlink.h"
#include <yajl/yajl_gen.h> // required by amxj/amxj_variant.h
#include "amxj/amxj_variant.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include <string.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "../common/mock.h"
#include "test_netlink.h"

static void s_testhelper_create_or_update_device(amxc_var_t* port, bool active, bool device_already_exists, const char* expect_tags) {
    expect_string(__wrap_gmap_query_open_ext, expression, "self interface && (eth || wifi) && .NetDevIndex != 0");
    will_return(__wrap_gmap_query_open_ext, NULL);
    gmap_eth_dev_netlink_init();

    // GIVEN an active device, that does not exists in gmap, whose port does not exist yet,
    const char* mac = "11:22:AA:BB:CC:DD";
    amxc_var_t values;
    amxc_var_init(&values);
    amxc_var_set_type(&values, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, &values, "Test", __func__);

    // EXPECT device to be created, with correct mac, values, flags, and it will already exists
    will_return(__wrap_gmap_devices_createDeviceOrGetKey, (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "id1",
        .will_return_already_exists = device_already_exists,
        .will_return_success = true,
        .expected_key1 = "Test",
        .expected_value_string1 = __func__,
    }));
    expect_string(__wrap_gmap_devices_createDeviceOrGetKey, mac, mac);
    expect_string(__wrap_gmap_devices_createDeviceOrGetKey, tags, expect_tags);

    // WHEN calling create_or_update
    gmap_eth_dev_netlink_create_or_update_device(mac, &values, active, 123, port);

    amxc_var_clean(&values);

    gmap_eth_dev_netlink_stop();
}

void test_gmap_eth_dev_netlink_create_or_update_device__did_not_exist(UNUSED void** state) {
    amxc_var_t* wifi_port = test_util_create_port("myWifiPort", "");
    amxc_var_t* eth_port = test_util_create_port("myEthPort", NULL);

    s_testhelper_create_or_update_device(NULL, false, false, "lan edev mac physical");
    s_testhelper_create_or_update_device(wifi_port, false, false, "lan edev mac physical wifi");
    s_testhelper_create_or_update_device(eth_port, false, false, "lan edev mac physical eth");
    s_testhelper_create_or_update_device(NULL, true, false, "lan edev mac physical");
    s_testhelper_create_or_update_device(wifi_port, false, false, "lan edev mac physical wifi");

    amxc_var_delete(&wifi_port);
    amxc_var_delete(&eth_port);
}

void test_gmap_eth_dev_netlink_create_or_update_device__becomes_inactive(UNUSED void** state) {
    amxc_var_t* eth_port = test_util_create_port("myport", NULL);

    // EXPECT the device to become unlinked
    expect_string(__wrap_gmap_devices_unlink, upper, "myport");
    expect_string(__wrap_gmap_devices_unlink, lower, "id1");
    expect_string(__wrap_gmap_device_set, key, "id1");
    // EXPECT the device tags and values to be updated
    expect_string(__wrap_gmap_device_setTag, key, "id1");
    expect_string(__wrap_gmap_device_setTag, tags, "lan edev mac physical eth");
    expect_value(__wrap_gmap_device_setTag, expression, NULL);
    expect_value(__wrap_gmap_device_setTag, mode, gmap_traverse_this);
    expect_any(__wrap_gmap_device_set, values);


    s_testhelper_create_or_update_device(eth_port, false, true, "lan edev mac physical eth");

    amxc_var_delete(&eth_port);
}

void test_gmap_eth_dev_netlink_create_or_update_device__becomes_active_eth(UNUSED void** state) {
    amxc_var_t* eth_port = test_util_create_port("myport", NULL);

    // EXPECT the device to be linked to the port in gmap
    expect_string(__wrap_gmap_devices_setLink, upper, "myport");
    expect_string(__wrap_gmap_devices_setLink, lower, "id1");
    expect_string(__wrap_gmap_devices_setLink, type, "ethernet");
    expect_string(__wrap_gmap_device_set, key, "id1");
    // EXPECT the device tags and values to be updated
    expect_string(__wrap_gmap_device_setTag, key, "id1");
    expect_string(__wrap_gmap_device_setTag, tags, "lan edev mac physical eth");
    expect_value(__wrap_gmap_device_setTag, expression, NULL);
    expect_value(__wrap_gmap_device_setTag, mode, gmap_traverse_this);
    expect_any(__wrap_gmap_device_set, values);

    s_testhelper_create_or_update_device(eth_port, true, true, "lan edev mac physical eth");

    amxc_var_delete(&eth_port);
}

void test_gmap_eth_dev_netlink_create_or_update_device__becomes_active_wifi(UNUSED void** state) {
    amxc_var_t* wifi_port = test_util_create_port("myport", "");

    // EXPECT the device to be linked to the port in gmap
    expect_string(__wrap_gmap_devices_setLink, upper, "myport");
    expect_string(__wrap_gmap_devices_setLink, lower, "id1");
    expect_string(__wrap_gmap_devices_setLink, type, "wifi");
    expect_string(__wrap_gmap_device_set, key, "id1");
    // EXPECT the device tags and values to be updated
    expect_string(__wrap_gmap_device_setTag, key, "id1");
    expect_string(__wrap_gmap_device_setTag, tags, "lan edev mac physical wifi");
    expect_value(__wrap_gmap_device_setTag, expression, NULL);
    expect_value(__wrap_gmap_device_setTag, mode, gmap_traverse_this);
    expect_any(__wrap_gmap_device_set, values);

    s_testhelper_create_or_update_device(wifi_port, true, true, "lan edev mac physical wifi");

    amxc_var_delete(&wifi_port);
}



