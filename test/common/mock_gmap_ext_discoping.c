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

#include "mock_gmap_ext_discoping.h"

#include <stdarg.h> // needed for cmocka
#include <setjmp.h> // needed for cmocka
#include <unistd.h> // needed for cmocka
#include <cmocka.h>
#include "test-setup.h"
#include <malloc.h>
#include <string.h>

#include "test-util.h"

bool __wrap_gmap_ext_discoping_new(gmap_ext_discoping_t** discoping, amxo_parser_t* parser) {
    assert_non_null(discoping);
    assert_ptr_equal(parser, get_dummy_parser());
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) mock();
    assert_null(mock->leak_canary);
    mock->leak_canary = calloc(1, 1);
    *discoping = (gmap_ext_discoping_t*) mock;
    return true;
}

void __wrap_gmap_ext_discoping_delete(gmap_ext_discoping_t** discoping) {
    assert_non_null(discoping);
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) *discoping;
    assert_non_null(mock);
    assert_non_null(mock->leak_canary);
    free(mock->leak_canary);
    mock->leak_canary = NULL;
    free(mock->netdevname);
    mock->netdevname = NULL;
    free(mock->ip);
    mock->ip = NULL;
    free(mock->mac);
    mock->mac = NULL;
    *discoping = NULL;
}

bool __wrap_gmap_ext_discoping_open(gmap_ext_discoping_t* discoping, const char* devname, const char* mac, const char* ip) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    mock->open_count++;
    assert_null(mock->netdevname);
    assert_null(mock->mac);
    assert_null(mock->ip);
    assert_non_null(devname);
    assert_non_null(mac);
    assert_non_null(ip);
    mock->netdevname = strdup(devname);
    mock->mac = strdup(mac);
    mock->ip = strdup(ip);
    return true;
}

bool __wrap_gmap_ext_discoping_close(gmap_ext_discoping_t* discoping, const char* devname) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    assert_non_null(devname);
    if(mock->netdevname == NULL) {
        return false;
    }
    mock->close_count++;
    assert_string_equal(mock->netdevname, devname);
    free(mock->netdevname);
    mock->netdevname = NULL;
    free(mock->ip);
    mock->ip = NULL;
    free(mock->mac);
    mock->mac = NULL;
    return true;
}

void __wrap_gmap_ext_discoping_set_on_up_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_up_cb_t up_cb) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    mock->up_cb = up_cb;
}

void __wrap_gmap_ext_discoping_set_on_down_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_down_cb_t down_cb) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    mock->down_cb = down_cb;
}

void __wrap_gmap_ext_discoping_set_on_collision_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_collision_cb_t collision_cb) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    mock->collision_cb = collision_cb;
}

void __wrap_gmap_ext_discoping_set_userdata(gmap_ext_discoping_t* discoping, void* userdata) {
    mock_gmap_ext_discoping_t* mock = (mock_gmap_ext_discoping_t*) discoping;
    assert_non_null(mock);
    mock->userdata = userdata;
}

void mock_gmap_ext_discoping_assert(mock_gmap_ext_discoping_t* mock, int expected_opencount, int expected_closecount, const char* expected_netdevname, const char* expected_mac, const char* expected_ip) {
    assert_non_null(mock);
    if(expected_netdevname != NULL) {
        assert_non_null(mock->netdevname);
        assert_non_null(mock->mac);
        assert_non_null(mock->ip);
        assert_string_equal(mock->netdevname, expected_netdevname);
        assert_string_equal(mock->mac, expected_mac);
        assert_string_equal(mock->ip, expected_ip);
    } else {
        assert_null(expected_mac);
        assert_null(expected_ip);
        assert_null(mock->netdevname);
        assert_null(mock->mac);
        assert_null(mock->ip);
    }
    assert_int_equal(expected_opencount, mock->open_count);
    assert_int_equal(expected_closecount, mock->close_count);
}

void __wrap_gmap_ext_discoping_verify(gmap_ext_discoping_t* discoping, const char* ip, const char* mac) {
    assert_non_null(discoping);
    check_expected(ip);
    check_expected(mac);
}

void mock_gmap_ext_discoping_expect_verify(const char* ip, const char* mac) {
    expect_string(__wrap_gmap_ext_discoping_verify, ip, ip);
    expect_check(__wrap_gmap_ext_discoping_verify, mac, test_util_equals_ignorecase, mac);
}

void __wrap_gmap_ext_discoping_verify_once(gmap_ext_discoping_t* discoping, const char* ip, const char* mac) {
    assert_non_null(discoping);
    check_expected(ip);
    check_expected(mac);
}

void mock_gmap_ext_discoping_expect_verify_once(const char* ip, const char* mac) {
    expect_string(__wrap_gmap_ext_discoping_verify_once, ip, ip);
    expect_check(__wrap_gmap_ext_discoping_verify_once, mac, test_util_equals_ignorecase, mac);
}

void __wrap_gmap_ext_discoping_mark_seen_network(gmap_ext_discoping_t* discoping, const char* ip, const char* mac) {
    assert_non_null(discoping);
    check_expected(ip);
    check_expected(mac);
}

void mock_gmap_ext_discoping_expect_mark_seen_network(const char* ip, const char* mac) {
    expect_string(__wrap_gmap_ext_discoping_mark_seen_network, ip, ip);
    expect_check(__wrap_gmap_ext_discoping_mark_seen_network, mac, test_util_equals_ignorecase, mac);
}

void __wrap_gmap_ext_discoping_set_periodic_reverify_enabled(gmap_ext_discoping_t* discoping, const char* ip, bool enabled) {
    assert_non_null(discoping);
    check_expected(ip);
    check_expected(enabled);
}

void mock_gmap_ext_discoping_expect_set_periodic_reverify_enabled(const char* ip, bool enabled) {
    expect_string(__wrap_gmap_ext_discoping_set_periodic_reverify_enabled, ip, ip);
    expect_value(__wrap_gmap_ext_discoping_set_periodic_reverify_enabled, enabled, enabled);
}