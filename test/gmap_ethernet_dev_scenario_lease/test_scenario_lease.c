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
#include <yajl/yajl_gen.h> // required by amxj/amxj_variant.h
#include "amxj/amxj_variant.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include <string.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "../common/mock.h"
#include "test_scenario_lease.h"

void test_gmap_eth_dev_scenario_lease_new(UNUSED void** state) {
    // GIVEN a dummy bus, dummy dhcp server and a gmap-mod-ethernet-dev
    // a dummy bus:
    amxd_dm_t* dm = get_dummy_dm();
    will_return(__wrap_amxb_be_who_has, get_dummy_bus_ctx());
    // a dummy dhcp server:
    static const char* odl_defs = "dummy-dhcp-server.odl";
    assert_int_equal(0, amxo_parser_parse_file(get_dummy_parser(), odl_defs, amxd_dm_get_root(dm)));
    // a gmap-mod-ethernet-dev:
    expect_string(__wrap_gmap_query_open_ext, expression, "self interface && (eth || wifi) && .NetDevIndex != 0");
    will_return(__wrap_gmap_query_open_ext, NULL);
    assert_int_equal(0, _gmap_eth_dev_main(0, dm, get_dummy_parser()));
    test_util_handle_events();

    // EXPECTED that device will be created
    expect_string(__wrap_gmap_devices_createDeviceOrGetKey, mac, "98:76:54:32:10:2E");
    will_return(__wrap_gmap_devices_createDeviceOrGetKey, (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "id1",
        .will_return_already_exists = false,
        .will_return_success = true,
    }));
    expect_string(__wrap_gmap_devices_createDeviceOrGetKey, tags, "lan edev mac physical ipv4 ipv6 dhcp");
    expect_string(__wrap_gmap_device_set, key, "id1");
    expect_string(__wrap_gmap_device_setTag, key, "id1");
    expect_any(__wrap_gmap_device_setTag, tags);
    expect_value(__wrap_gmap_device_setTag, expression, NULL);
    expect_value(__wrap_gmap_device_setTag, mode, gmap_traverse_this);
    expect_any(__wrap_gmap_device_set, values);

    // WHEN a new lease happens
    amxd_object_t* obj = amxd_dm_findf(dm, "DHCPv4.Server.");
    assert_non_null(obj);
    amxc_var_t* notifParams = test_util_read_json_from_file("lease_new_notif_params.json");
    amxd_object_emit_signal(obj, "lease:new", notifParams);
    amxc_var_delete(&notifParams);
    test_util_handle_events();

    // cleanup:
    assert_int_equal(0, _gmap_eth_dev_main(1, dm, get_dummy_parser()));

}

void test_gmap_eth_dev_scenario_lease_remove(UNUSED void** state) {
    // GIVEN a dummy bus, dummy dhcp server and a gmap-mod-ethernet-dev
    // a dummy bus:
    amxd_dm_t* dm = get_dummy_dm();
    will_return(__wrap_amxb_be_who_has, get_dummy_bus_ctx());
    // a dummy dhcp server:
    static const char* odl_defs = "dummy-dhcp-server.odl";
    assert_int_equal(0, amxo_parser_parse_file(get_dummy_parser(), odl_defs, amxd_dm_get_root(dm)));
    // a gmap-mod-ethernet-dev:
    expect_string(__wrap_gmap_query_open_ext, expression, "self interface && (eth || wifi) && .NetDevIndex != 0");
    will_return(__wrap_gmap_query_open_ext, NULL);
    assert_int_equal(0, _gmap_eth_dev_main(0, dm, get_dummy_parser()));
    test_util_handle_events();

    // EXPECTED that the IP address will be removed
    // find key by mac:
    expect_string(__wrap_gmap_devices_findByMac, mac, "98:76:54:32:10:2E");
    will_return(__wrap_gmap_devices_findByMac, strdup("key-of-my-device"));
    // remove ip of key:
    expect_string(__wrap_gmap_ip_device_delete_address, key, "key-of-my-device");
    expect_string(__wrap_gmap_ip_device_delete_address, address, "192.168.1.113");
    will_return(__wrap_gmap_ip_device_delete_address, amxd_status_ok);

    // WHEN a lease is removed
    amxd_object_t* obj = amxd_dm_findf(dm, "DHCPv4.Server.");
    assert_non_null(obj);
    amxc_var_t* notifParams = test_util_read_json_from_file("lease_remove_notif_params.json");
    amxd_object_emit_signal(obj, "lease:remove", notifParams);
    amxc_var_delete(&notifParams);
    test_util_handle_events();

    // cleanup:
    assert_int_equal(0, _gmap_eth_dev_main(1, dm, get_dummy_parser()));
}

void test_gmap_eth_dev_scenario_lease_remove_unknown(UNUSED void** state) {
    // GIVEN a dummy bus, dummy dhcp server and a gmap-mod-ethernet-dev
    // a dummy bus:
    amxd_dm_t* dm = get_dummy_dm();
    will_return(__wrap_amxb_be_who_has, get_dummy_bus_ctx());
    // a dummy dhcp server:
    static const char* odl_defs = "dummy-dhcp-server.odl";
    assert_int_equal(0, amxo_parser_parse_file(get_dummy_parser(), odl_defs, amxd_dm_get_root(dm)));
    // a gmap-mod-ethernet-dev:
    expect_string(__wrap_gmap_query_open_ext, expression, "self interface && (eth || wifi) && .NetDevIndex != 0");
    will_return(__wrap_gmap_query_open_ext, NULL);
    assert_int_equal(0, _gmap_eth_dev_main(0, dm, get_dummy_parser()));
    test_util_handle_events();

    // EXPECTED that there is no device with that mac
    // find key by mac:
    expect_string(__wrap_gmap_devices_findByMac, mac, "98:76:54:32:10:2E");
    will_return(__wrap_gmap_devices_findByMac, NULL);

    // WHEN a lease is removed
    amxd_object_t* obj = amxd_dm_findf(dm, "DHCPv4.Server.");
    assert_non_null(obj);
    amxc_var_t* notifParams = test_util_read_json_from_file("lease_remove_notif_params.json");
    amxd_object_emit_signal(obj, "lease:remove", notifParams);
    amxc_var_delete(&notifParams);
    test_util_handle_events();

    // THEN nothing happens since there is no device with that mac

    // cleanup:
    assert_int_equal(0, _gmap_eth_dev_main(1, dm, get_dummy_parser()));
}
