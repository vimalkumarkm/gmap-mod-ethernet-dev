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

#include <fcntl.h>
#include "gmap_eth_dev.h"
#include "gmap_eth_dev_bridgesseen.h"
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
#include "test_bridgesseen.h"

#ifndef ARRAY_SIZE
#define ARRAY_SIZE(a) (sizeof(a) / sizeof(a[0]))
#endif

static void s_assert_string_eq_or_null(const char* string1, const char* string2) {
    if(string1 == NULL) {
        assert_null(string2);
    } else {
        assert_non_null(string2);
        assert_string_equal(string1, string2);
    }
}

static void s_testhelper_get_bridges_to_wait_for(const char* ip_protocol, const char* config, const char* expected_bridge1, const char* expected_bridge2, const char* expected_bridge3) {
    // GIVEN a list of bridges in `config`

    // EXPECT the config to be retrieved
    mock_gmap_devices_wait_for_bridges_config_t config_struct = {};
    if(0 == strcmp(ip_protocol, "ipv4")) {
        config_struct.wait_for_bridges_ipv4 = config;
    } else if(0 == strcmp(ip_protocol, "ipv6")) {
        config_struct.wait_for_bridges_ipv6 = config;
    } else {
        fail();
    }
    will_return(__wrap_gmap_config_get, &config_struct);

    // WHEN parsing this list of bridges in the config
    amxc_var_t* wait_for = gmap_eth_dev_bridgesseen_get_bridges_to_wait_for(ip_protocol);
    assert_non_null(wait_for);

    // THEN the bridges are in the parsed result
    s_assert_string_eq_or_null(GETI_CHAR(wait_for, 0), expected_bridge1);
    s_assert_string_eq_or_null(GETI_CHAR(wait_for, 1), expected_bridge2);
    s_assert_string_eq_or_null(GETI_CHAR(wait_for, 2), expected_bridge3);
    s_assert_string_eq_or_null(GETI_CHAR(wait_for, 3), NULL);

    amxc_var_delete(&wait_for);
}

void test_gmap_eth_dev_bridgesseen_get_bridges_to_wait_for(UNUSED void** state) {
    s_testhelper_get_bridges_to_wait_for("ipv4", "", NULL, NULL, NULL);
    s_testhelper_get_bridges_to_wait_for("ipv4", "bridge1", "bridge1", NULL, NULL);
    s_testhelper_get_bridges_to_wait_for("ipv4", "bridge-lan_bridge,bridge-guest_bridge", "bridge-lan_bridge", "bridge-guest_bridge", NULL);
    s_testhelper_get_bridges_to_wait_for("ipv4", ",b,c", "", "b", "c");

    s_testhelper_get_bridges_to_wait_for("ipv6", "", NULL, NULL, NULL);
    s_testhelper_get_bridges_to_wait_for("ipv6", "bridge1", "bridge1", NULL, NULL);
    s_testhelper_get_bridges_to_wait_for("ipv6", "bridge-lan_bridge,bridge-guest_bridge", "bridge-lan_bridge", "bridge-guest_bridge", NULL);
    s_testhelper_get_bridges_to_wait_for("ipv6", ",b,c", "", "b", "c");
}

typedef struct {
    const char* bridge;
    const char* ip;
    bool expect_complete;
} bridge_ip_t;

static void s_testhelper_mark_seen(const char* waitfor,
                                   bridge_ip_t* bridge_ips, size_t nb_bridge_ips
                                   ) {
    bool was_complete = false;
    mock_gmap_devices_wait_for_bridges_config_t config_struct = {.wait_for_bridges_ipv4 = waitfor, .wait_for_bridges_ipv6 = waitfor};
    will_return_maybe(__wrap_gmap_config_get, &config_struct);

    // GIVEN a tracker of which bridges are seen
    gmap_eth_dev_bridgesseen_t* bridgesseen = NULL;
    gmap_eth_dev_bridgesseen_new(&bridgesseen);
    assert_non_null(bridgesseen);

    for(size_t i = 0; i < nb_bridge_ips; i++) {
        bool init_after_bridges_called = false;
        // EXPECT the initialization that follows when the last bridge was seen to be called, if it was the last.
        if(!was_complete && bridge_ips[i].expect_complete) {
            will_return(__wrap_gmap_eth_dev_init_after_bridges, &init_after_bridges_called);
        }
        // WHEN telling the tracker that a bridge was seen
        gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, bridge_ips[i].bridge, bridge_ips[i].ip);
        // THEN the initialization-after-last-bridge was called, when it was the last.
        if(!was_complete && bridge_ips[i].expect_complete) {
            assert_true(init_after_bridges_called);
            was_complete = true;
        } else {
            assert_false(init_after_bridges_called);
        }
    }

    gmap_eth_dev_bridgesseen_delete(&bridgesseen);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__normal_case(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "192.168.1.1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = true}),
    }, 4);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__different_ordering(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "192.168.1.1", .expect_complete = true}),
    }, 4);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__bogus_bridges_instead_of_the_one_we_wait_for(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "irrelevant", .ip = "192.168.1.1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "irrelevant", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = false}),
    }, 4);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__no_ipv4_for_one_bridge(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = false}),
    }, 3);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__no_ipv6_for_one_bridge(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "192.168.1.1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = false}),
    }, 3);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__nonsense_data(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "", .ip = "192.168.1.1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = NULL, .ip = "fe80::2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = NULL, .expect_complete = false}),
    }, 4);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__more_bridges_after_already_seen_all_expected_ones(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1,bridge2", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "192.168.1.1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "192.168.1.2", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge2", .ip = "fe80::2", .expect_complete = true}),
        ((bridge_ip_t) {.bridge = "bridge3", .ip = "fe80::3", .expect_complete = true}),
        ((bridge_ip_t) {.bridge = "bridge4", .ip = "fe80::4", .expect_complete = true}),
    }, 6);
}

void test_gmap_eth_dev_bridgesseen_mark_seen__only_one_bridge(UNUSED void** state) {
    s_testhelper_mark_seen("bridge1", (bridge_ip_t[]) {
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "fe80::1", .expect_complete = false}),
        ((bridge_ip_t) {.bridge = "bridge1", .ip = "192.168.1.1", .expect_complete = true}),
    }, 2);
}

void test_gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(UNUSED void** state) {
    bool init_called = false;

    // GIVEN a tracker of which bridges are seen, and a configuration of which bridges are expected to be seen
    gmap_eth_dev_bridgesseen_t* bridgesseen = NULL;
    gmap_eth_dev_bridgesseen_new(&bridgesseen);
    assert_non_null(bridgesseen);
    mock_gmap_devices_wait_for_bridges_config_t config_struct = {.wait_for_bridges_ipv4 = "bridge1,bridge2", .wait_for_bridges_ipv6 = "bridge1,bridge2"};
    will_return_always(__wrap_gmap_config_get, &config_struct);

    // WHEN checking if they're all seen, THEN they're not all seen (because none were seen so far)
    assert_false(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));

    // WHEN seeing all bridges and their IP except one
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge1", "192.168.1.1");
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge2", "192.168.1.2");
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge1", "fe80::7ab6:9fe1:1da0:250");

    // THEN nothing happens

    // EXPECT the initialiazition will start that is supposed to start after the last bridge is seen
    will_return(__wrap_gmap_eth_dev_init_after_bridges, &init_called);

    // WHEN the last bridge's is seen (completeley, so also its second IP now)
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge2", "fe80::d6:64ff:fe80:f0b8");

    // THEN the initialization-after-all-bridges was called
    assert_true(init_called);

    // THEN all bridges are considered to be seen
    assert_true(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));
    assert_true(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));

    gmap_eth_dev_bridgesseen_delete(&bridgesseen);
}

void test_gmap_eth_dev_bridgesseen_check_if_all_bridges_seen__nothing_to_wait_for(UNUSED void** state) {
    // GIVEN a tracker that tracks which bridges are seen, and a configuration that says we're not
    //       waiting for any bridges
    gmap_eth_dev_bridgesseen_t* bridgesseen = NULL;
    gmap_eth_dev_bridgesseen_new(&bridgesseen);
    assert_non_null(bridgesseen);
    // not waiting for any bridges:
    mock_gmap_devices_wait_for_bridges_config_t config_struct = {.wait_for_bridges_ipv4 = "", .wait_for_bridges_ipv6 = ""};
    will_return_maybe(__wrap_gmap_config_get, &config_struct);

    // EXPECT the init-after-all-bridges-are-seen to be called
    will_return(__wrap_gmap_eth_dev_init_after_bridges, NULL);

    // WHEN asking whether all bridges are seen
    assert_true(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));

    gmap_eth_dev_bridgesseen_delete(&bridgesseen);
}

void test_gmap_eth_dev_bridgesseen_check_if_all_bridges_seen__different_ipv4_ipv6(UNUSED void** state) {
    bool init_called = false;

    // GIVEN a tracker of which bridges are seen, and a configuration that says bridge2 does not need ipv6 but bridge1 does
    gmap_eth_dev_bridgesseen_t* bridgesseen = NULL;
    gmap_eth_dev_bridgesseen_new(&bridgesseen);
    assert_non_null(bridgesseen);
    mock_gmap_devices_wait_for_bridges_config_t config_struct = {.wait_for_bridges_ipv4 = "bridge1,bridge2", .wait_for_bridges_ipv6 = "bridge1"};
    will_return_always(__wrap_gmap_config_get, &config_struct);

    // WHEN checking if they're all seen, THEN they're not all seen (because none were seen so far)
    assert_false(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));

    // WHEN seeing all bridges and their IP except one
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge1", "fe80::7ab6:9fe1:1da0:250");
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge1", "192.168.1.1");
    // THEN nothing happens

    // EXPECT the initialiazition will start that is supposed to start after the last bridge is seen
    will_return(__wrap_gmap_eth_dev_init_after_bridges, &init_called);

    // WHEN the last bridge's is seen (completeley, so also its second IP now)
    gmap_eth_dev_bridgesseen_mark_seen(bridgesseen, "bridge2", "192.168.1.2");

    // THEN the initialization-after-all-bridges was called
    assert_true(init_called);

    // THEN all bridges are considered to be seen
    assert_true(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));
    assert_true(gmap_eth_dev_bridgesseen_check_if_all_bridges_seen(bridgesseen));

    gmap_eth_dev_bridgesseen_delete(&bridgesseen);
}