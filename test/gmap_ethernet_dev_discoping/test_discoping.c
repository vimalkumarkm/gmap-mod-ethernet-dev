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
#include "gmap_eth_dev.h"
#include "gmap_eth_dev_discoping.h"
#include <yajl/yajl_gen.h> // required by amxj/amxj_variant.h
#include "amxj/amxj_variant.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include "amxd/amxd_object.h"
#include <string.h>
#include <amxd/amxd_transaction.h>
#include <arpa/inet.h>
#include <gmap/extensions/ip/gmap_ext_ipaddress.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "../common/mock_gmap.h"
#include "test_discoping.h"
#include "../common/mock_discoping.h"

static gmap_eth_dev_discoping_t* s_testhelper_new_discoping(gmap_query_t* query_mac, gmap_query_t* query_ip) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    expect_string(__wrap_gmap_query_open_ext, expression, "bridge mac interface lan && .PhysAddress != '' && .NetDevName != ''");
    will_return(__wrap_gmap_query_open_ext, query_mac);
    expect_string(__wrap_gmap_query_open_ext, expression, "bridge && (ipv4 || ipv6)");
    will_return(__wrap_gmap_query_open_ext, query_ip);
    gmap_eth_dev_discoping_new(&discoping, get_dummy_parser());
    assert_non_null(discoping);
    return discoping;
}

/** construct result that gmap_device_get will return */
static amxc_var_t* s_retval_of_gmap_get(const char* key, const char* netdev_name, const char* mac) {
    amxc_var_t* dev;
    amxc_var_new(&dev);
    amxc_var_set_type(dev, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, dev, "Key", key);
    amxc_var_add_key(cstring_t, dev, "PhysAddress", mac);
    amxc_var_add_key(cstring_t, dev, "NetDevName", netdev_name);
    return dev;
}

static gmap_eth_dev_discoping_t* s_testhelper_new_discoping_ext(gmap_query_t* query_mac, gmap_query_t* query_ip,
                                                                mock_discoping_t* mock_ext_discoping, bool has_mac) {
    gmap_eth_dev_discoping_t* discoping = NULL;

    will_return(__wrap_discoping_new, mock_ext_discoping);
    gmap_client_init(get_dummy_bus_ctx());
    discoping = s_testhelper_new_discoping(query_mac, query_ip);
    test_util_parse_odl("dummy-gmap.odl");
    test_util_parse_odl("gmap-mockdata-bridge.odl");
    if(has_mac) {
        test_util_parse_odl("gmap-mockdata-bridge-mac.odl");
    }
    test_util_handle_events();

    return discoping;
}

static void s_set_ip_data(gmap_query_t* query_ip, const char* mac, gmap_query_action_t action) {
    amxc_var_t bridge_query_fields;
    amxc_var_t* gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", mac);

    amxc_var_init(&bridge_query_fields);
    amxc_var_set_type(&bridge_query_fields, AMXC_VAR_ID_HTABLE);

    amxc_var_add_key(cstring_t, &bridge_query_fields, "Key", "bridge1");
    amxc_var_add_key(cstring_t, &bridge_query_fields, "PhysAddress", mac);
    amxc_var_add_key(cstring_t, &bridge_query_fields, "NetDevName", "bridge_netdevname");

    query_ip->fn(query_ip, "bridge1", &bridge_query_fields, action);

    amxc_var_clean(&bridge_query_fields);
    amxc_var_delete(&gmap_bridge);
}

static void s_remove_ip_data(gmap_query_t* query_ip, const char* mac) {
    amxc_var_t bridge_query_fields;
    amxc_var_init(&bridge_query_fields);
    amxc_var_set_type(&bridge_query_fields, AMXC_VAR_ID_HTABLE);

    amxc_var_add_key(cstring_t, &bridge_query_fields, "Key", "bridge1");
    amxc_var_add_key(cstring_t, &bridge_query_fields, "PhysAddress", mac);
    amxc_var_add_key(cstring_t, &bridge_query_fields, "NetDevName", "bridge_netdevname");

    query_ip->fn(query_ip, "bridge1", &bridge_query_fields, gmap_query_expression_stop_matching);

    test_util_handle_events();
    amxc_var_clean(&bridge_query_fields);
}

static void s_test_gmap_eth_dev_discoping__bridge_new_ip(const char* odl_file, const char* ip) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge without IP
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, true);
    mock_discoping_expect_get_open_sockets_none();

    // WHEN the bridge receives a new IP
    test_util_parse_odl(odl_file);
    test_util_handle_events();

    //s_bridge_receives_first_new_ip(&query_ip, gmap_bridge, "0b:07:01:0d:09:03");
    s_set_ip_data(&query_ip, "0b:07:01:0d:09:03", gmap_query_expression_start_matching);
    test_util_handle_events();

    // THEN it started listening on incoming ARP messages
    mock_discoping_assert(&mock_ext_discoping, 1, 0, "bridge_netdevname", "0b:07:01:0d:09:03", ip);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_new_ip(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_ip("gmap-mockdata-bridge-ip.odl", "192.168.1.1");
}

void test_gmap_eth_dev_discoping__bridge_new_ipv6(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_ip("gmap-mockdata-bridge-ipv6.odl", "2a02:1802:94:43c0::1");
}

static void s_test_gmap_eth_dev_discoping__bridge_new_ip_no_mac(const char* odl) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge without IP and without mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    // Note: no `mock_discoping_expect_get_open_sockets_none();` needed because not queried when no mac.

    // WHEN the bridge receives a new IP
    test_util_parse_odl(odl);
    test_util_handle_events();

    s_set_ip_data(&query_ip, NULL, gmap_query_expression_start_matching);
    test_util_handle_events();

    // THEN it does not start listening on incoming ARP messages yet
    mock_discoping_assert(&mock_ext_discoping, 0, 0, NULL, NULL, NULL);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_new_ipv4_no_mac(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_ip_no_mac("gmap-mockdata-bridge-ip.odl");
}

void test_gmap_eth_dev_discoping__bridge_new_ipv6_no_mac(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_ip_no_mac("gmap-mockdata-bridge-ipv6.odl");
}

static void s_set_mac_data(amxc_var_t* bridge_query_fields, amxc_var_t* gmap_bridge, const char* odl, const char* mac) {
    amxc_var_t* old_mac_var = NULL;
    test_util_parse_odl(odl);
    amxc_var_set_type(bridge_query_fields, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, bridge_query_fields, "Key", "bridge1");
    amxc_var_add_key(cstring_t, bridge_query_fields, "PhysAddress", mac);
    amxc_var_add_key(cstring_t, bridge_query_fields, "NetDevName", "bridge_netdevname");
    if(gmap_bridge != NULL) {
        old_mac_var = amxc_var_take_key(gmap_bridge, "PhysAddress");
        amxc_var_delete(&old_mac_var);
        amxc_var_add_key(cstring_t, gmap_bridge, "PhysAddress", mac);
        assert_string_equal(GET_CHAR(gmap_bridge, "PhysAddress"), mac);
    }
}

/** this is for when the bridge did not have a mac before. */
static void s_bridge_receives_first_new_mac(gmap_query_t* query_mac, amxc_var_t* gmap_bridge) {
    amxc_var_t bridge_query_fields;
    amxc_var_init(&bridge_query_fields);
    s_set_mac_data(&bridge_query_fields, gmap_bridge, "gmap-mockdata-bridge-mac.odl", "0b:07:01:0d:09:03");
    query_mac->fn(query_mac, "bridge1", &bridge_query_fields, gmap_query_expression_start_matching);
    test_util_handle_events();
    amxc_var_clean(&bridge_query_fields);
}

static void s_bridge_changes_mac(gmap_query_t* query_mac, amxc_var_t* gmap_bridge, const char* odl, const char* new_mac) {
    amxc_var_t bridge_query_fields;
    amxc_var_init(&bridge_query_fields);
    s_set_mac_data(&bridge_query_fields, gmap_bridge, odl, new_mac);
    query_mac->fn(query_mac, "bridge1", &bridge_query_fields, gmap_query_device_updated);
    test_util_handle_events();
    amxc_var_clean(&bridge_query_fields);
}

void test_gmap_eth_dev_discoping__bridge_new_mac_no_ip(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};

    // GIVEN an discoping and a gmap bridge without IP and without mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    mock_discoping_expect_get_open_sockets_none();

    // WHEN the bridge receives a new MAC
    s_bridge_receives_first_new_mac(&query_mac, NULL);

    // THEN it does not start listening on incoming ARP messages yet
    mock_discoping_assert(&mock_ext_discoping, 0, 0, NULL, NULL, NULL);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
}

static void s_test_gmap_eth_dev_discoping__bridge_new_mac_already_has_ip(const char* odl, const char* ip) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge with IP and without mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    mock_discoping_expect_get_open_sockets_none();

    test_util_parse_odl(odl);
    test_util_handle_events();

    s_set_ip_data(&query_ip, NULL, gmap_query_expression_start_matching);
    test_util_handle_events();
    // WHEN the bridge receives a new MAC
    s_bridge_receives_first_new_mac(&query_mac, gmap_bridge);

    // THEN it started listening on incoming ARP/NDP messages
    mock_discoping_assert(&mock_ext_discoping, 1, 0, "bridge_netdevname", "0b:07:01:0d:09:03", ip);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_new_mac_already_has_ipv4(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_mac_already_has_ip("gmap-mockdata-bridge-ip.odl", "192.168.1.1");
}

void test_gmap_eth_dev_discoping__bridge_new_mac_already_has_ipv6(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_new_mac_already_has_ip("gmap-mockdata-bridge-ipv6.odl", "2a02:1802:94:43c0::1");
}

static void s_test_gmap_eth_dev_discoping__bridge_already_had_ip(const char* odl, const char* ip) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", "0b:07:01:0d:09:03");
    will_return(__wrap_discoping_new, &mock_ext_discoping);

    // GIVEN a gmap bridge with IP
    gmap_client_init(get_dummy_bus_ctx());
    test_util_parse_odl("dummy-gmap.odl");
    test_util_parse_odl("gmap-mockdata-bridge.odl");
    test_util_parse_odl("gmap-mockdata-bridge-mac.odl");
    test_util_parse_odl(odl);
    test_util_handle_events();
    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", ip, "0b:07:01:0d:09:03");

    // WHEN starting discoping
    discoping = s_testhelper_new_discoping(&query_mac, &query_ip);
    s_set_ip_data(&query_ip, "0b:07:01:0d:09:03", gmap_query_expression_start_matching);

    // THEN it started listening on incoming ARP messages
    mock_discoping_assert(&mock_ext_discoping, 1, 0, "bridge_netdevname", "0b:07:01:0d:09:03", ip);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_already_had_ipv4(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_already_had_ip("gmap-mockdata-bridge-ip.odl", "192.168.1.1");
}

void test_gmap_eth_dev_discoping__bridge_already_had_ipv6(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_already_had_ip("gmap-mockdata-bridge-ipv6.odl", "2a02:1802:94:43c0::1");
}

static void s_create_bridge_and_discoping(
    mock_discoping_t* mock_ext_discoping,
    amxc_var_t** gmap_bridge,
    gmap_eth_dev_discoping_t** discoping,
    gmap_query_t* query_mac,
    gmap_query_t* query_ip,
    const char* ip_odl,
    const char* ip) {

    *gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", "0b:07:01:0d:09:03");
    will_return(__wrap_discoping_new, mock_ext_discoping);
    gmap_client_init(get_dummy_bus_ctx());
    test_util_parse_odl("dummy-gmap.odl");
    test_util_parse_odl("gmap-mockdata-bridge.odl");
    test_util_parse_odl("gmap-mockdata-bridge-mac.odl");
    mock_discoping_expect_get_open_sockets_none();
    test_util_parse_odl(ip_odl);
    test_util_handle_events();

    *discoping = s_testhelper_new_discoping(query_mac, query_ip);
    s_set_ip_data(query_ip, "0b:07:01:0d:09:03", gmap_query_expression_start_matching);
    test_util_handle_events();

    mock_discoping_assert(mock_ext_discoping, 1, 0, "bridge_netdevname", "0b:07:01:0d:09:03", ip);
}

static void s_create_bridge_and_discoping_ipv4(
    mock_discoping_t* mock_ext_discoping,
    amxc_var_t** gmap_bridge,
    gmap_eth_dev_discoping_t** discoping,
    gmap_query_t* query_mac,
    gmap_query_t* query_ip) {
    s_create_bridge_and_discoping(mock_ext_discoping, gmap_bridge, discoping, query_mac, query_ip, "gmap-mockdata-bridge-ip.odl", "192.168.1.1");
}

static void s_test_gmap_eth_dev_discoping__bridge_ip_removed(const char* ip_odl, const char* ip, const char* path) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxd_trans_t trans;

    // GIVEN an discoping with opened "arp socket":
    s_create_bridge_and_discoping(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip, ip_odl, ip);

    // WHEN the ip of the bridge is removed
    amxd_trans_init(&trans);
    amxd_trans_select_pathf(&trans, path);
    amxd_trans_del_inst(&trans, 1, NULL);
    assert_int_equal(amxd_status_ok, amxd_trans_apply(&trans, get_dummy_dm()));
    amxd_trans_clean(&trans);

    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", ip, "0b:07:01:0d:09:03");
    test_util_handle_events();

    s_remove_ip_data(&query_ip, "0b:07:01:0d:09:03");

    // THEN it stopped listening on incoming ARP/NDP messages
    mock_discoping_assert(&mock_ext_discoping, 1, 1, NULL, NULL, NULL);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_ipv4_removed(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_ip_removed("gmap-mockdata-bridge-ip.odl", "192.168.1.1", "Devices.Device.bridge1.IPv4Address.");
}

void test_gmap_eth_dev_discoping__bridge_ipv6_removed(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_ip_removed("gmap-mockdata-bridge-ipv6.odl", "2a02:1802:94:43c0::1", "Devices.Device.bridge1.IPv6Address.");
}

static void s_test_gmap_eth_dev_discoping__bridge_ip_changes(const char* odl_ip, const char* odl_ip2, const char* ip_old, const char* new_ip, UNUSED const char* path) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping with opened "arp socket":
    s_create_bridge_and_discoping(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip, odl_ip, ip_old);

    // WHEN the IP changes
    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", ip_old, "0b:07:01:0d:09:03"); // for ip del
    test_util_parse_odl(odl_ip2);
    s_set_ip_data(&query_ip, "0b:07:01:0d:09:03", gmap_query_device_updated);
    test_util_handle_events();

    // THEN it closed and opened the ARP socket, with the new IP
    mock_discoping_assert_log(&mock_ext_discoping, 0, "open", "0b:07:01:0d:09:03", ip_old, "bridge_netdevname");
    mock_discoping_assert_log(&mock_ext_discoping, 1, "close", "0b:07:01:0d:09:03", ip_old, "bridge_netdevname");
    mock_discoping_assert_log(&mock_ext_discoping, 2, "open", "0b:07:01:0d:09:03", new_ip, "bridge_netdevname");

    assert_int_equal(3, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_ipv4_changes(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_ip_changes("gmap-mockdata-bridge-ip.odl", "gmap-mockdata-bridge-ip2.odl", "192.168.1.1", "192.168.1.2", "Devices.Device.bridge1.IPv4Address.1.");
}

void test_gmap_eth_dev_discoping__bridge_ipv6_changes(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__bridge_ip_changes("gmap-mockdata-bridge-ipv6.odl", "gmap-mockdata-bridge-ipv6_2.odl", "2a02:1802:94:43c0::1", "2a02:1802:94:43c0::2", "Devices.Device.bridge1.IPv6Address.1.");
}

static void s_test_discoping_up(const char* ip, uint32_t family, const char* expected_address_scope, const char* expected_address_source) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping with opened "arp socket":
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT the device to be created
    mock_gmap_expect_createDeviceOrGetKey("00:11:22:ff:ee:dd", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "id1",
        .will_return_already_exists = false,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    // EXPECT the IP to be added to the device
    mock_gmap_expect_ip_device_get_address("id1", family, ip, NULL);
    mock_gmap_expect_ip_device_add_address("id1", family, ip, expected_address_scope, "reachable", expected_address_source, false, amxd_status_ok);

    // WHEN an IP is reachable according to discoping
    mock_ext_discoping.up_cb(ip, family, "00:11:22:ff:ee:dd", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_up(UNUSED void** state) {
    s_test_discoping_up("192.168.1.100", AF_INET, "global", "Static");
}

void test_gmap_eth_dev_discoping__ipv6_discoping_up(UNUSED void** state) {
    s_test_discoping_up("2a02:1802:94:43c0::1", AF_INET6, "global", "Static");
}

void test_gmap_eth_dev_discoping__ipv4_discoping_up_autoip(UNUSED void** state) {
    s_test_discoping_up("169.254.42.120", AF_INET, "link", "AutoIP");
}

void test_gmap_eth_dev_discoping__ipv6_discoping_up_link_local(UNUSED void** state) {
    s_test_discoping_up("fe80::a:b:c:100", AF_INET6, "link", "Static");
}

void test_gmap_eth_dev_discoping__ipv4_discoping_up_twice(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxc_var_t* address_data = NULL;

    // GIVEN an discoping that already received that an IP is up
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);
    mock_gmap_expect_createDeviceOrGetKey("00:11:22:ff:ee:dd", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "id1",
        .will_return_already_exists = false,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    mock_gmap_expect_ip_device_get_address("id1", AF_INET, "192.168.1.100", NULL);
    mock_gmap_expect_ip_device_add_address("id1", AF_INET, "192.168.1.100", "global", "reachable", "Static", false, amxd_status_ok);
    mock_ext_discoping.up_cb("192.168.1.100", AF_INET, "00:11:22:ff:ee:dd", mock_ext_discoping.userdata);

    // EXPECT the device to be already exist
    mock_gmap_expect_createDeviceOrGetKey("00:11:22:ff:ee:dd", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "id1",
        .will_return_already_exists = true,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    mock_gmap_expect_setTag("id1", "ipv4 ipv6", NULL, gmap_traverse_this);
    // EXPECT the IP to already exist:
    amxc_var_new(&address_data);
    amxc_var_set_type(address_data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, address_data, "Status", "not reachable");
    amxc_var_add_key(bool, address_data, "Reserved", true);
    mock_gmap_expect_ip_device_get_address("id1", AF_INET, "192.168.1.100", address_data);
    // EXPECT the IP to be updated
    mock_gmap_expect_ip_device_set_address("id1", AF_INET, "192.168.1.100", NULL, "reachable", NULL, true, amxd_status_ok);

    // WHEN an IP is announced again as reachable:
    mock_ext_discoping.up_cb("192.168.1.100", AF_INET, "00:11:22:ff:ee:dd", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_down_exist_not_owned(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxc_var_t* address_data = NULL;

    // GIVEN an discoping
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT device to be found
    mock_gmap_expect_findByMac("00:11:22:AA:BB:cc", "mykey");
    // EXPECT ip to exist
    amxc_var_new(&address_data);
    amxc_var_set_type(address_data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, address_data, "Status", "reachable");
    amxc_var_add_key(cstring_t, address_data, "AddressSource", "DHCP");
    amxc_var_add_key(bool, address_data, "Reserved", true);
    mock_gmap_expect_ip_device_get_address("mykey", AF_INET, "192.168.1.123", address_data);
    // EXPECT ip to be marked as unreachable
    mock_gmap_expect_ip_device_set_address("mykey", AF_INET, "192.168.1.123", NULL,
                                           "not reachable", NULL, true, amxd_status_ok);

    // WHEN an IP goes down
    mock_ext_discoping.down_cb("192.168.1.123", AF_INET, "00:11:22:Aa:bB:cc", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

static void s_test_gmap_eth_dev_discoping__discoping_down_exist_owned(const char* ip, uint32_t family) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxc_var_t* address_data = NULL;

    // GIVEN an discoping
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT device to be found
    mock_gmap_expect_findByMac("00:11:22:AA:BB:cc", "mykey");
    // EXPECT ip to exist
    amxc_var_new(&address_data);
    amxc_var_set_type(address_data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, address_data, "Status", "reachable");
    amxc_var_add_key(cstring_t, address_data, "AddressSource", "Static");
    amxc_var_add_key(bool, address_data, "Reserved", true);
    mock_gmap_expect_ip_device_get_address("mykey", family, ip, address_data);
    // EXPECT ip to be deleted
    mock_gmap_expect_ip_device_delete_address("mykey", family, ip, amxd_status_ok);

    // WHEN an IP goes down
    mock_ext_discoping.down_cb(ip, family, "00:11:22:Aa:bB:cc", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_down_exist_owned(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__discoping_down_exist_owned("192.168.1.123", AF_INET);
}

void test_gmap_eth_dev_discoping__ipv6_discoping_down_exist_owned(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__discoping_down_exist_owned("2a02:1802:94:43c0::1", AF_INET6);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_down_ip_does_not_exist(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT device to be found
    mock_gmap_expect_findByMac("00:11:22:AA:BB:cc", "mykey");
    // EXPECT ip to not exist, and nothing else to happen.
    mock_gmap_expect_ip_device_get_address("mykey", AF_INET, "192.168.1.123", NULL);

    // WHEN an IP goes down
    mock_ext_discoping.down_cb("192.168.1.123", AF_INET, "00:11:22:Aa:bB:cc", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_down_device_does_not_exist(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT device to not be found, and nothing else to happen.
    mock_gmap_expect_findByMac("00:11:22:AA:BB:cc", NULL);

    // WHEN an IP goes down
    mock_ext_discoping.down_cb("192.168.1.123", AF_INET, "00:11:22:Aa:bB:cc", mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

static void s_test_gmap_eth_dev_discoping__discoping_collision(const char* ip, uint32_t family) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxc_var_t maclist;
    amxc_var_t* address_data;
    amxc_var_init(&maclist);
    amxc_var_set_type(&maclist, AMXC_VAR_ID_LIST);

    // GIVEN an discoping
    s_create_bridge_and_discoping_ipv4(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip);

    // EXPECT some devices to exist, some not
    mock_gmap_expect_createDeviceOrGetKey("aA:Bb:00:00:00:01", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "dev1",
        .will_return_already_exists = true,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    mock_gmap_expect_createDeviceOrGetKey("aA:Bb:00:00:00:02", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "dev2",
        .will_return_already_exists = true,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    mock_gmap_expect_createDeviceOrGetKey("aA:Bb:00:00:00:03", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "dev3",
        .will_return_already_exists = false,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    mock_gmap_expect_setTag("dev1", "ipv4 ipv6", NULL, gmap_traverse_this);
    mock_gmap_expect_setTag("dev2", "ipv4 ipv6", NULL, gmap_traverse_this);
    // EXPECT some addresses to exist, some not
    // dev1:
    mock_gmap_expect_ip_device_get_address("dev1", family, ip, NULL);
    // dev2:
    amxc_var_new(&address_data);
    amxc_var_set_type(address_data, AMXC_VAR_ID_HTABLE);
    amxc_var_add_key(cstring_t, address_data, "Status", "reachable");
    amxc_var_add_key(bool, address_data, "Reserved", true);
    amxc_var_add_key(bool, address_data, "AddressSource", "DHCP");
    mock_gmap_expect_ip_device_get_address("dev2", family, ip, address_data);
    // dev3:
    mock_gmap_expect_ip_device_get_address("dev3", family, ip, NULL);
    // EXPECT addresses to be created or updated
    mock_gmap_expect_ip_device_add_address("dev1", family, ip, "global", "error", "Static", false, amxd_status_ok);
    mock_gmap_expect_ip_device_set_address("dev2", family, ip, NULL, "error", NULL, true, amxd_status_ok);
    mock_gmap_expect_ip_device_add_address("dev3", family, ip, "global", "error", "Static", false, amxd_status_ok);

    // WHEN a collision happens
    amxc_var_add(cstring_t, &maclist, "aa:BB:00:00:00:01");
    amxc_var_add(cstring_t, &maclist, "aa:BB:00:00:00:02");
    amxc_var_add(cstring_t, &maclist, "aa:BB:00:00:00:03");
    mock_ext_discoping.collision_cb(ip, family, &maclist, mock_ext_discoping.userdata);

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
    amxc_var_clean(&maclist);
}

void test_gmap_eth_dev_discoping__ipv4_discoping_collision(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__discoping_collision("192.168.1.2", AF_INET);
}

void test_gmap_eth_dev_discoping__ipv6_discoping_collision(UNUSED void** state) {
    s_test_gmap_eth_dev_discoping__discoping_collision("2a02:1802:94:43c0::1", AF_INET6);
}

void test_gmap_eth_dev_discoping__bridge_changes_mac(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge with IP and mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", NULL);
    test_util_parse_odl("gmap-mockdata-bridge-ip.odl");
    test_util_handle_events();
    mock_discoping_expect_get_open_sockets_none();
    s_bridge_receives_first_new_mac(&query_mac, gmap_bridge);

    // EXPECT the open socket will be returned
    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", "192.168.1.1", "0b:07:01:0d:09:03");

    // WHEN the bridge receives a new MAC
    s_bridge_changes_mac(&query_mac, gmap_bridge, "gmap-mockdata-bridge-mac2.odl", "0b:07:01:0d:09:02");

    // THEN it closed the old socket on which it must not send anymore
    mock_discoping_assert_log(&mock_ext_discoping, 1, "close", "0b:07:01:0d:09:03", "192.168.1.1", "bridge_netdevname");

    // AND THEN it opened the new socket
    mock_discoping_assert_log(&mock_ext_discoping, 2, "open", "0b:07:01:0d:09:02", "192.168.1.1", "bridge_netdevname");

    // AND THEN it did nothing else
    assert_int_equal(3, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

void test_gmap_eth_dev_discoping__bridge_notif_for_irrelevant_field(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge with IP and mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", NULL);
    test_util_parse_odl("gmap-mockdata-bridge-ip.odl");
    test_util_handle_events();
    mock_discoping_expect_get_open_sockets_none();
    s_bridge_receives_first_new_mac(&query_mac, gmap_bridge);
    assert_int_equal(1, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));

    // WHEN a bridge change happens for a irrelevant field (so the relevant fields stay the same)
    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", "192.168.1.1", "0b:07:01:0d:09:03");
    s_bridge_changes_mac(&query_mac, gmap_bridge, "gmap-mockdata-bridge-mac.odl", "0b:07:01:0d:09:03");

    // THEN nothing happens (except the no-op)
    assert_int_equal(2, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));
    mock_discoping_assert_log(&mock_ext_discoping, 1,
                              "open", // <-- already opened => no-op.
                              "0b:07:01:0d:09:03",
                              "192.168.1.1",
                              "bridge_netdevname");

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}

static void s_test_mac_and_ip_change_at_same_time(bool ip_query_first) {
    const char* odl_ip = "gmap-mockdata-bridge-ip.odl";
    const char* odl_ip2 = "gmap-mockdata-bridge-ip2.odl";
    const char* ip_old = "192.168.1.1";
    const char* new_ip = "192.168.1.2";
    const char* mac_old = "0b:07:01:0d:09:03";
    const char* mac_new = "0b:07:01:0d:09:02";

    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;
    amxc_var_t bridge_query_fields;

    // GIVEN an discoping with opened "arp socket":
    s_create_bridge_and_discoping(&mock_ext_discoping, &gmap_bridge, &discoping, &query_mac, &query_ip, odl_ip, ip_old);

    mock_discoping_expect_get_open_sockets_none();
    s_bridge_receives_first_new_mac(&query_mac, gmap_bridge);
    test_util_handle_events();

    // WHEN the IP changes and the MAC changes at the same time
    test_util_parse_odl(odl_ip2);

    // new data of new mac:
    amxc_var_init(&bridge_query_fields);
    s_set_mac_data(&bridge_query_fields, gmap_bridge, "gmap-mockdata-bridge-mac2.odl", mac_new);

    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", ip_old, mac_old);
    mock_discoping_expect_get_open_sockets_one("bridge_netdevname", new_ip, mac_new);

    if(ip_query_first) {
        // new data of new ip:
        s_set_ip_data(&query_ip, mac_new, gmap_query_device_updated);
        test_util_handle_events();
        query_mac.fn(&query_mac, "bridge1", &bridge_query_fields, gmap_query_device_updated);
    } else {
        query_mac.fn(&query_mac, "bridge1", &bridge_query_fields, gmap_query_device_updated);
        // new data of new ip:
        s_set_ip_data(&query_ip, mac_new, gmap_query_device_updated);
        test_util_handle_events();
    }

    amxc_var_dump(&mock_ext_discoping.log, 1);
    // THEN it closed and opened the ARP socket, with the new IP and MAC
    mock_discoping_assert_log(&mock_ext_discoping, 2,
                              "close",
                              mac_old,
                              ip_old,
                              "bridge_netdevname");
    mock_discoping_assert_log(&mock_ext_discoping, 3,
                              "open",
                              mac_new,
                              new_ip,
                              "bridge_netdevname");
    // some repeated no-op opens
    mock_discoping_assert_log(&mock_ext_discoping, 4,
                              "open",
                              mac_new,
                              new_ip,
                              "bridge_netdevname");

    assert_int_equal(5, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
    amxc_var_clean(&bridge_query_fields);
}



void test_gmap_eth_dev_discoping__mac_query_while_ip_also_changed(UNUSED void** state) {
    s_test_mac_and_ip_change_at_same_time(false);
}

void test_gmap_eth_dev_discoping__ip_query_while_mac_also_changed(UNUSED void** state) {
    s_test_mac_and_ip_change_at_same_time(true);
}

void test_gmap_eth_dev_discoping__multiple_sockets_mac_change(UNUSED void** state) {
    gmap_eth_dev_discoping_t* discoping = NULL;
    gmap_query_t query_mac = {0};
    gmap_query_t query_ip = {0};
    mock_discoping_t mock_ext_discoping = {0};
    amxc_var_t* gmap_bridge = NULL;

    // GIVEN an discoping and a gmap bridge with two IPs and a mac
    discoping = s_testhelper_new_discoping_ext(&query_mac, &query_ip, &mock_ext_discoping, false);
    gmap_bridge = s_retval_of_gmap_get("bridge1", "bridge_netdevname", NULL);
    test_util_parse_odl("gmap-mockdata-bridge-ip.odl");
    test_util_parse_odl("gmap-mockdata-bridge-ipv6.odl");
    test_util_handle_events();
    mock_discoping_expect_get_open_sockets_none();
    s_bridge_receives_first_new_mac(&query_mac, gmap_bridge);

    // EXPECT the two open socket will be returned
    amxc_var_t* list = NULL;
    amxc_var_new(&list);
    amxc_var_set_type(list, AMXC_VAR_ID_LIST);
    {
        amxc_var_t* entry = amxc_var_add_new(list);
        amxc_var_set_type(entry, AMXC_VAR_ID_HTABLE);
        amxc_var_add_new_key_cstring_t(entry, "mac", "0b:07:01:0d:09:03");
        amxc_var_add_new_key_cstring_t(entry, "ip", "192.168.1.1");
        amxc_var_add_new_key_cstring_t(entry, "netdev_name", "bridge_netdevname");
    }
    {
        amxc_var_t* entry = amxc_var_add_new(list);
        amxc_var_set_type(entry, AMXC_VAR_ID_HTABLE);
        amxc_var_add_new_key_cstring_t(entry, "mac", "0b:07:01:0d:09:03");
        amxc_var_add_new_key_cstring_t(entry, "ip", "2a02:1802:94:43c0::1");
        amxc_var_add_new_key_cstring_t(entry, "netdev_name", "bridge_netdevname");
    }
    will_return(__wrap_discoping_get_open_sockets, list);

    // WHEN the bridge receives a new MAC
    s_bridge_changes_mac(&query_mac, gmap_bridge, "gmap-mockdata-bridge-mac2.odl", "0b:07:01:0d:09:02");

    // THEN it closed the old two socket on which it must not send anymore
    mock_discoping_assert_log(&mock_ext_discoping, 2, "close", "0b:07:01:0d:09:03", "192.168.1.1", "bridge_netdevname");
    mock_discoping_assert_log(&mock_ext_discoping, 3, "close", "0b:07:01:0d:09:03", "2a02:1802:94:43c0::1", "bridge_netdevname");

    // AND THEN it opened the two new sockets
    mock_discoping_assert_log(&mock_ext_discoping, 4, "open", "0b:07:01:0d:09:02", "192.168.1.1", "bridge_netdevname");
    mock_discoping_assert_log(&mock_ext_discoping, 5, "open", "0b:07:01:0d:09:02", "2a02:1802:94:43c0::1", "bridge_netdevname");

    // AND THEN it did nothing else
    assert_int_equal(6, amxc_llist_size(amxc_var_constcast(amxc_llist_t, &mock_ext_discoping.log)));

    expect_value(__wrap_gmap_query_close, query, &query_mac);
    expect_value(__wrap_gmap_query_close, query, &query_ip);

    gmap_eth_dev_discoping_delete(&discoping);
    amxc_var_delete(&gmap_bridge);
}