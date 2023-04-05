/****************************************************************************
**
** SPDX-License-Identifier: BSD-2-Clause-Patent
**
** SPDX-FileCopyrightText: Copyright (c) 2023 SoftAtHome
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

#include "gmap_eth_dev.h"
#include "gmap_eth_dev_neighbors.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include "amxd/amxd_object.h"
#include "amxd/amxd_transaction.h"

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "../common/mock_gmap.h"
#include "../common/mock_gmap_ext_discoping.h"
#include "test_neighbors.h"
#include <arpa/inet.h>
#include <string.h>

static void s_expect_dev_create(const char* mac, const char* key, bool already_exists) {
    mock_gmap_expect_createDeviceOrGetKey(mac, (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = key,
        .will_return_already_exists = already_exists,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6",
        .expected_discovery_source = "neigh",
    }));
    if(already_exists) {
        mock_gmap_expect_setTag("id6", "ipv4 ipv6", NULL, gmap_traverse_this);
    }
}

void test_gmap_eth_dev_neighbors__startup_entries(void** state) {
    amxc_var_t* ip_found = NULL;

    // GIVEN netdev with populated bridgetables
    test_util_parse_odl("netdev-dm.odl");
    test_util_parse_odl("netdev-mockdata-bridges.odl");
    test_util_parse_odl("netdev-mockdata-neigh.odl");
    test_util_handle_events();

    // EXPECT devices will be created in gmap
    s_expect_dev_create("00:00:00:00:00:07", "id7", false);
    s_expect_dev_create("00:00:00:00:00:05", "id5", false);
    s_expect_dev_create("00:00:00:00:00:06", "id6", true);

    // EXPECT IP that does not exist in gmap, will be verified
    mock_gmap_expect_ip_device_get_address("id7", AF_INET, "169.254.1.7", NULL);
    mock_gmap_ext_discoping_expect_verify("169.254.1.7", "00:00:00:00:00:07");

    // EXPECT IP that exists will not be verified
    amxc_var_new(&ip_found);
    amxc_var_set_type(ip_found, AMXC_VAR_ID_HTABLE);
    mock_gmap_expect_ip_device_get_address("id5", AF_INET, "192.168.1.5", ip_found);

    // EXPECT IP that does not exist in gmap, will be verified
    mock_gmap_expect_ip_device_get_address("id6", AF_INET, "192.168.1.6", NULL);
    mock_gmap_ext_discoping_expect_verify("192.168.1.6", "00:00:00:00:00:06");

    // WHEN starting gmap-mod-ethernet-dev
    test_setup_component_init(state);
    test_util_handle_events();
}

void test_gmap_eth_dev_neighbors__notification_new_entries(void** state) {
    amxc_var_t* ip_found = NULL;

    // GIVEN a gmap-mod-ethernet-dev and a netdev with empty bridgetables
    test_util_parse_odl("netdev-dm.odl");
    test_util_parse_odl("netdev-mockdata-bridges.odl");
    test_setup_component_init(state);
    test_util_handle_events();

    // EXPECT devices will be created in gmap
    s_expect_dev_create("00:00:00:00:00:05", "id5", false);
    s_expect_dev_create("00:00:00:00:00:06", "id6", true);
    s_expect_dev_create("00:00:00:00:00:07", "id7", false);

    // EXPECT IP that exists will not be touched
    amxc_var_new(&ip_found);
    amxc_var_set_type(ip_found, AMXC_VAR_ID_HTABLE);
    mock_gmap_expect_ip_device_get_address("id5", AF_INET, "192.168.1.5", ip_found);

    // EXPECT IP that does not exist in gmap, will be added
    mock_gmap_expect_ip_device_get_address("id6", AF_INET, "192.168.1.6", NULL);
    mock_gmap_expect_ip_device_add_address("id6", AF_INET, "192.168.1.6", GMAP_IP_SCOPE_GLOBAL, GMAP_IP_STATUS_REACHABLE, "Static", false, amxd_status_ok);

    // EXPECT that the new IP will be watched by discoping (so we know when it becomes unreachable)
    mock_gmap_ext_discoping_expect_mark_seen("192.168.1.6", "00:00:00:00:00:06");

    // EXPECT that the second IP that does not exist in gmap, will be added
    mock_gmap_expect_ip_device_get_address("id7", AF_INET, "169.254.1.7", NULL);
    mock_gmap_expect_ip_device_add_address("id7", AF_INET, "169.254.1.7", GMAP_IP_SCOPE_LINK, GMAP_IP_STATUS_REACHABLE, "AutoIP", false, amxd_status_ok);

    // EXPECT that the second IP will be watched by discoping (so we know when it becomes unreachable)
    mock_gmap_ext_discoping_expect_mark_seen("169.254.1.7", "00:00:00:00:00:07");

    // EXPECT error, incomplete, unreachable IPs will not be created
    // (nothing to do to expect that)

    // WHEN new items are added to the bridgetable
    test_util_parse_odl("netdev-mockdata-neigh.odl");
    test_util_handle_events();
}


static void s_set_state(const char* ip_state) {
    amxd_trans_t trans;
    amxd_trans_init(&trans);
    amxd_trans_set_attr(&trans, amxd_tattr_change_ro, true);
    amxd_trans_select_pathf(&trans, "NetDev.Link.bridge1.Neigh.myip");
    amxd_trans_set_cstring_t(&trans, "State", ip_state);
    assert_int_equal(amxd_status_ok, amxd_trans_apply(&trans, get_dummy_dm()));
    amxd_trans_clean(&trans);
    test_util_handle_events();
}

static void s_init_with_ip(void** test_state, const char* ip_state) {
    test_util_parse_odl("netdev-dm.odl");
    test_util_parse_odl("netdev-mockdata-bridges.odl");
    test_util_parse_odl("netdev-mockdata-neigh-reachable.odl");
    test_util_handle_events();
    s_set_state(ip_state);
    test_util_handle_events();
    if(0 == strcmp(ip_state, "reachable")) {
        s_expect_dev_create("00:00:00:00:01:23", "myid", false);
        mock_gmap_expect_ip_device_get_address("myid", AF_INET, "192.168.1.123", NULL);
        mock_gmap_ext_discoping_expect_verify("192.168.1.123", "00:00:00:00:01:23");
    }
    test_setup_component_init(test_state);
    test_util_handle_events();
}

static void s_testhelper_notification_become(void** test_state, const char* old_ip_state, const char* new_ip_state, bool expect_creation) {
    // GIVEN a reachable ip netdev's neighbor table with state `old_ip_state`
    s_init_with_ip(test_state, old_ip_state);

    if(expect_creation) {
        // EXPECT device and ip to be created:
        s_expect_dev_create("00:00:00:00:01:23", "myid", false);
        mock_gmap_expect_ip_device_get_address("myid", AF_INET, "192.168.1.123", NULL);
        mock_gmap_expect_ip_device_add_address("myid", AF_INET, "192.168.1.123",
                                               GMAP_IP_SCOPE_GLOBAL, GMAP_IP_STATUS_REACHABLE, "Static", false, amxd_status_ok);

        // EXPECT that the IP will be watched by discoping (so we know when it becomes unreachable)
        mock_gmap_ext_discoping_expect_mark_seen("192.168.1.123", "00:00:00:00:01:23");
    } else {
        // EXPECT no ip to be created
    }

    // WHEN a neighbor entry in NetDev changes state to `new_ip_state`
    s_set_state(new_ip_state);
}

void test_gmap_eth_dev_neighbors__notification_change_reachable_to_stale(void** test_state) {
    s_testhelper_notification_become(test_state, "reachable", "stale", false);
}

void test_gmap_eth_dev_neighbors__notification_change_stale_to_reachable(void** test_state) {
    s_testhelper_notification_become(test_state, "stale", "reachable", true);
}

void test_gmap_eth_dev_neighbors__notification_change_reachable_to_error(void** test_state) {
    s_testhelper_notification_become(test_state, "reachable", "error", false);
}

void test_gmap_eth_dev_neighbors__notification_change_error_to_reachable(void** test_state) {
    s_testhelper_notification_become(test_state, "error", "reachable", true);
}

void test_gmap_eth_dev_neighbors__notification_change_probe_to_reachable(void** test_state) {
    s_testhelper_notification_become(test_state, "probe", "reachable", true);
}

void test_gmap_eth_dev_neighbors__notification_change_failed_to_reachable(void** test_state) {
    s_testhelper_notification_become(test_state, "failed", "reachable", true);
}

void test_gmap_eth_dev_neighbors__notification_change_stale_to_error(void** test_state) {
    s_testhelper_notification_become(test_state, "stale", "error", false);
}

void test_gmap_eth_dev_neighbors__notification_change_error_to_stale(void** test_state) {
    s_testhelper_notification_become(test_state, "error", "stale", false);
}

void test_gmap_eth_dev_neighbors__notification_change_nonsense(void** test_state) {
    s_testhelper_notification_become(test_state, "nonsense", "more nonsense", false);
}