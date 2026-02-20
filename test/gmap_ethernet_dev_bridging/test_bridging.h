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

#if !defined(__GMAP_ETH_DEV_TEST_BRIDGING_H__)
#define __GMAP_ETH_DEV_TEST_BRIDGING_H__

#ifdef __cplusplus
extern "C" {
#endif


/* test_bridging_discovery.c */
int test_setup_bridging_discovery(void** state);
int test_teardown_bridging_discovery(void** state);

void test_gmap_eth_dev_bridging_discovery__no_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__unsupported_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__unsupported_bridging_event(void** state);
void test_gmap_eth_dev_bridging_discovery__unsupported_bridging_func(void** state);
void test_gmap_eth_dev_bridging_discovery__supported_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__delayed_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__canceled_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__delayed_canceled_bridging(void** state);
void test_gmap_eth_dev_bridging_discovery__bad_param(void** state);
void test_gmap_eth_dev_bridging_discovery__twice(void** state);


/* test_bridging_listener.c */
int test_setup_bridging_listener(void** state);
int test_teardown_bridging_listener(void** state);

void test_gmap_eth_dev_bridging_listener__init_no_bridging(void** state);
void test_gmap_eth_dev_bridging_listener__init_twice(void** state);
void test_gmap_eth_dev_bridging_listener__initial_fetch(void** state);
void test_gmap_eth_dev_bridging_listener__mac_add(void** state);
void test_gmap_eth_dev_bridging_listener__mac_remove(void** state);
void test_gmap_eth_dev_bridging_listener__mac_bad_event(void** state);
void test_gmap_eth_dev_bridging_listener__mac_multiple_events(void** state);
void test_gmap_eth_dev_bridging_listener__mac_bad_subscribe(void** state);
void test_gmap_eth_dev_bridging_listener__mac_second_subscription(void** state);
void test_gmap_eth_dev_bridging_listener__mac_multiple_ports(void** state);
void test_gmap_eth_dev_bridging_listener__mac_unsubscribe(void** state);
void test_gmap_eth_dev_bridging_listener__macs_for_port(void** state);
void test_gmap_eth_dev_bridging_listener__port_bad_subscribe(void** state);
void test_gmap_eth_dev_bridging_listener__rename_port(void** state);
void test_gmap_eth_dev_bridging_listener__rename_port_with_macs(void** state);
void test_gmap_eth_dev_bridging_listener__rename_management_port(void** state);
void test_gmap_eth_dev_bridging_listener__clear_management_port(void** state);
void test_gmap_eth_dev_bridging_listener__remove_port(void** state);
void test_gmap_eth_dev_bridging_listener__remove_management_port(void** state);
void test_gmap_eth_dev_bridging_listener__remove_bridge(void** state);
void test_gmap_eth_dev_bridging_listener__add_ports(void** state);
void test_gmap_eth_dev_bridging_listener__unsubscribe_port(void** state);


/* test_bridging_linking.c */
int test_setup_bridging_linking(void** state);
int test_teardown_bridging_linking(void** state);

void test_gmap_eth_dev_bridging_linker__bad_init(void** state);
void test_gmap_eth_dev_bridging_linker__init(void** state);
void test_gmap_eth_dev_bridging_linker__init_initial_fetch(void** state);
void test_gmap_eth_dev_bridging_linker__new_mac(void** state);
void test_gmap_eth_dev_bridging_linker__new_mac_device_exists(void** state);
void test_gmap_eth_dev_bridging_linker__new_mac_active_device(void** state);
void test_gmap_eth_dev_bridging_linker__new_mac_active_device_exists(void** state);
void test_gmap_eth_dev_bridging_linker__removed_mac(void** state);
void test_gmap_eth_dev_bridging_linker__removed_mac_device_exists(void** state);

#ifdef __cplusplus
}
#endif

#endif
