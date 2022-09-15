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

#include <stdarg.h> // needed for cmocka
#include <setjmp.h> // needed for cmocka
#include <unistd.h> // needed for cmocka
#include <cmocka.h>

 #include <fcntl.h>
#include "gmap_eth_dev_entrypoint.h"
#include <yajl/yajl_gen.h> // required by amxj/amxj_variant.h
#include "amxj/amxj_variant.h"
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include <string.h>
#include <stdio.h>
#include <sys/socket.h>
#include "../common/mock_gmap.h"
#include <sys/socket.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "test_scenario_vendorclass.h"

#define TEST_GMAP_FIELD_NAME_VENDOR_CLASS_ID "VendorClassID"


/**
 * cmocka callback that checks @ref __wrap_gmap_device_set `value` argument
 *
 * Checks if it contains expected vendor class id field value.
 *
 * @param functionArgumentUntyped: the `value` argument as passed to @ref __wrap_gmap_device_set
 * @param expectedVendorClassUntyped: the expected vendor class id field value
 */
static int s_hasExpectedVendorClass(LargestIntegralType functionArgumentUntyped,
                                    LargestIntegralType expectedVendorClassUntyped) {
    amxc_var_t* values = (void*) functionArgumentUntyped;
    const char* expectedVendorClass = (void*) expectedVendorClassUntyped;

    if(GET_ARG(values, TEST_GMAP_FIELD_NAME_VENDOR_CLASS_ID) == NULL) {
        printf("%s: '" TEST_GMAP_FIELD_NAME_VENDOR_CLASS_ID "' missing\n", __FUNCTION__);
        return 0;
    }

    const char* actualVendorClass = GET_CHAR(values, TEST_GMAP_FIELD_NAME_VENDOR_CLASS_ID);

    if(0 != strcmp(actualVendorClass, expectedVendorClass)) {
        printf("%s: '" TEST_GMAP_FIELD_NAME_VENDOR_CLASS_ID "' field expected '%s' but got '%s'\n",
               __FUNCTION__, expectedVendorClass, actualVendorClass);
        return 0;
    }

    return 1;
}

void test_gmap_eth_dev_scenario_vendorclass(UNUSED void** state) {
    // GIVEN a dummy bus, dummy dhcp server and a gmap-mod-ethernet-dev
    // a dummy bus:
    amxd_dm_t* dm = get_dummy_dm();
    // a dummy dhcp server:
    static const char* odl_defs = "dummy-dhcp-server.odl";
    assert_int_equal(0, amxo_parser_parse_file(get_dummy_parser(), odl_defs, amxd_dm_get_root(dm)));
    test_util_handle_events();
    // a gmap-mod-ethernet-dev:
    // (already initialized by @ref test_setup)

    // EXPECTED that vendorclass of the device will be set to "very fancy smartphone".
    mock_gmap_expect_createDeviceOrGetKey("12:AB:34:CD:56:EF", (&(mock_gmap_devices_createDeviceOrGetKey_mockdata_t) {
        .will_return_key = "the_id",
        .will_return_already_exists = false,
        .will_return_success = true,
        .expected_tags = "lan edev mac physical ipv4 ipv6 dhcp"
    }));
    expect_string(__wrap_gmap_device_setTag, key, "the_id");
    expect_any(__wrap_gmap_device_setTag, tags);
    expect_value(__wrap_gmap_device_setTag, expression, NULL);
    expect_value(__wrap_gmap_device_setTag, mode, gmap_traverse_this);
    expect_string(__wrap_gmap_device_set, key, "the_id");
    expect_check(__wrap_gmap_device_set, values, s_hasExpectedVendorClass, "very fancy smartphone");
    mock_gmap_expect_setActive("the_id", true, true);
    // EXPECT that the ip address initially does not exist in gmap
    mock_gmap_expect_ip_device_get_address("the_id", AF_INET, "192.168.1.123", NULL);
    // EXPECT that the ip address is added
    mock_gmap_expect_ip_device_add_address("the_id", AF_INET, "192.168.1.123", "global", "reachable", "DHCP", false, amxd_status_ok);

    // WHEN a lease happens
    amxd_object_t* obj = amxd_dm_findf(dm, "DHCPv4.Server.");
    assert_non_null(obj);
    amxc_var_t* notifParams = test_util_read_json_from_file("lease_new_notif_params.json");
    amxd_object_emit_signal(obj, "lease:new", notifParams);
    amxc_var_delete(&notifParams);
    test_util_handle_events();

    // cleanup:
    assert_int_equal(0, _gmap_eth_dev_main(1, dm, get_dummy_parser()));
}
