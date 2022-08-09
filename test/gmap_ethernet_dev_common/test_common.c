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
#include "amxd/amxd_object_event.h"
#include "amxo/amxo.h"
#include <string.h>

#include "../common/test-setup.h"
#include "../common/test-util.h"
#include "test_common.h"

void test_gmap_eth_dev_get_interface__normal(UNUSED void** state) {
    amxc_var_t* port_fields_output = NULL;
    amxc_var_t list_of_devices;

    // GIVEN a netdev index and a port
    uint32_t port_netdev_idx = 42;
    amxc_var_t* port_fields_input = test_util_create_port("myport", "11:22:33:44:55:66");
    amxc_var_add_key(uint32_t, port_fields_input, "NetDevIndex", port_netdev_idx);
    amxc_var_add_key(int32_t, port_fields_input, "MysteriousField", -512);

    // EXPECT device to be searched and its fields retrieved
    amxc_var_init(&list_of_devices);
    amxc_var_set_type(&list_of_devices, AMXC_VAR_ID_LIST);
    amxc_var_add(cstring_t, &list_of_devices, "myport");
    expect_string(__wrap_gmap_devices_find, expression, "self interface && (eth || wifi) && .NetDevIndex == 42");
    expect_value(__wrap_gmap_devices_find, flags, GMAP_NO_ACTIONS);
    will_return(__wrap_gmap_devices_find, &list_of_devices);
    expect_string(__wrap_gmap_device_get, key, "myport");
    will_return(__wrap_gmap_device_get, port_fields_input);

    // WHEN asking the fields of the gmap port with that index
    port_fields_output = gmap_eth_dev_get_interface(port_netdev_idx);

    // THEN we get the fields
    assert_non_null(port_fields_output);
    assert_int_equal(-512, GET_INT32(port_fields_output, "MysteriousField"));

    amxc_var_delete(&port_fields_output);
    amxc_var_delete(&port_fields_input);
    amxc_var_clean(&list_of_devices);
}

void test_gmap_eth_dev_get_interface__notFound(UNUSED void** state) {
    amxc_var_t list_of_devices;
    amxc_var_t* port_fields_output = NULL;

    // GIVEN a netdev index but no port
    uint32_t port_netdev_idx = 404;

    // EXPECT device to be searched and not found
    amxc_var_init(&list_of_devices);
    amxc_var_set_type(&list_of_devices, AMXC_VAR_ID_LIST);
    expect_string(__wrap_gmap_devices_find, expression, "self interface && (eth || wifi) && .NetDevIndex == 404");
    expect_value(__wrap_gmap_devices_find, flags, GMAP_NO_ACTIONS);
    will_return(__wrap_gmap_devices_find, &list_of_devices);

    // WHEN asking the fields of the gmap port with that index
    port_fields_output = gmap_eth_dev_get_interface(port_netdev_idx);

    // THEN we get nothing back
    assert_null(port_fields_output);

    amxc_var_clean(&list_of_devices);
}

void test_gmap_eth_dev_get_interface__error_in_find(UNUSED void** state) {
    amxc_var_t* port_fields_output = NULL;

    // GIVEN a netdev index but no port
    uint32_t port_netdev_idx = 124;

    // EXPECT device to be searched which yields an error
    expect_string(__wrap_gmap_devices_find, expression, "self interface && (eth || wifi) && .NetDevIndex == 124");
    expect_value(__wrap_gmap_devices_find, flags, GMAP_NO_ACTIONS);
    will_return(__wrap_gmap_devices_find, NULL);  // <-- the error

    // WHEN asking the fields of the gmap port with that index
    port_fields_output = gmap_eth_dev_get_interface(port_netdev_idx);

    // THEN we get nothing back
    assert_null(port_fields_output);
}

void test_gmap_eth_dev_get_interface__error_in_get(UNUSED void** state) {
    amxc_var_t list_of_devices;
    amxc_var_t* port_fields_output = NULL;

    // GIVEN a netdev index but no port
    uint32_t port_netdev_idx = 777;

    // EXPECT device to be searched and retrieved, where the latter yields an error
    amxc_var_init(&list_of_devices);
    amxc_var_set_type(&list_of_devices, AMXC_VAR_ID_LIST);
    amxc_var_add(cstring_t, &list_of_devices, "myport");
    expect_string(__wrap_gmap_devices_find, expression, "self interface && (eth || wifi) && .NetDevIndex == 777");
    expect_value(__wrap_gmap_devices_find, flags, GMAP_NO_ACTIONS);
    will_return(__wrap_gmap_devices_find, &list_of_devices);
    expect_string(__wrap_gmap_device_get, key, "myport");
    will_return(__wrap_gmap_device_get, NULL); // <-- the error

    // WHEN asking the fields of the gmap port with that index
    port_fields_output = gmap_eth_dev_get_interface(port_netdev_idx);

    // THEN we get nothing back
    assert_null(port_fields_output);

    amxc_var_clean(&list_of_devices);
}
