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

#if !defined(__GMAP_ETH_DEV_MOCK_EXT_ARPING_H__)
#define __GMAP_ETH_DEV_MOCK_EXT_ARPING_H__

#include "gmap/extensions/discoping/gmap_ext_discoping.h"

typedef struct {
    /** currently open one, otherwise NULL */
    char* netdevname;
    /** currently open one, otherwise NULL */
    char* mac;
    /** currently open one, otherwise NULL */
    char* ip;
    int32_t open_count;
    /** only actual closes (does not count when closing while not opened) */
    int close_count;
    gmap_ext_discoping_up_cb_t up_cb;
    gmap_ext_discoping_up_cb_t down_cb;
    gmap_ext_discoping_collision_cb_t collision_cb;
    void* userdata;
    void* leak_canary;
} mock_gmap_ext_discoping_t;

bool __wrap_gmap_ext_discoping_new(gmap_ext_discoping_t** discoping, amxo_parser_t* parser);
void __wrap_gmap_ext_discoping_delete(gmap_ext_discoping_t** discoping);

bool __wrap_gmap_ext_discoping_open(gmap_ext_discoping_t* discoping, const char* netdevname, const char* mac, const char* ip);
bool __wrap_gmap_ext_discoping_close(gmap_ext_discoping_t* discoping, const char* netdevname);

void __wrap_gmap_ext_discoping_set_on_up_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_up_cb_t up_cb);
void __wrap_gmap_ext_discoping_set_on_down_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_down_cb_t down_cb);
void __wrap_gmap_ext_discoping_set_on_collision_cb(gmap_ext_discoping_t* discoping, gmap_ext_discoping_collision_cb_t collision_cb);

void __wrap_gmap_ext_discoping_set_userdata(gmap_ext_discoping_t* discoping, void* userdata);

void mock_gmap_ext_discoping_assert(mock_gmap_ext_discoping_t* mock, int expected_opencount, int expected_closecount, const char* expected_devname, const char* expected_mac, const char* expected_ip);

void __wrap_gmap_ext_discoping_verify(gmap_ext_discoping_t* discoping, const char* ip, const char* mac);
void mock_gmap_ext_discoping_expect_verify(const char* ip, const char* mac);

void __wrap_gmap_ext_discoping_verify_once(gmap_ext_discoping_t* discoping, const char* ip, const char* mac);
void mock_gmap_ext_discoping_expect_verify_once(const char* ip, const char* mac);

void __wrap_gmap_ext_discoping_mark_seen_network(gmap_ext_discoping_t* discoping, const char* ip, const char* mac);
void mock_gmap_ext_discoping_expect_mark_seen_network(const char* ip, const char* mac);

void __wrap_gmap_ext_discoping_set_periodic_reverify_enabled(gmap_ext_discoping_t* discoping, const char* ip, bool enabled);
void mock_gmap_ext_discoping_expect_set_periodic_reverify_enabled(const char* ip, bool enabled);

#endif