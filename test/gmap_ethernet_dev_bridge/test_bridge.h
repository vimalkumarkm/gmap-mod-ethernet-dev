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

#if !defined(__GMAP_ETH_DEV_TEST_DISCOPING_H__)
#define __GMAP_ETH_DEV_TEST_DISCOPING_H__

#ifdef __cplusplus
extern "C" {
#endif

void test_gmap_eth_dev_bridge__bridge_new_ip(void** state);
void test_gmap_eth_dev_bridge__bridge_new_ipv6(void** state);
void test_gmap_eth_dev_bridge__bridge_already_had_ipv4(void** state);
void test_gmap_eth_dev_bridge__bridge_already_had_ipv6(void** state);
void test_gmap_eth_dev_bridge__bridge_new_ipv4_no_mac(void** state);
void test_gmap_eth_dev_bridge__bridge_new_ipv6_no_mac(void** state);
void test_gmap_eth_dev_bridge__bridge_new_mac_no_ip(void** state);
void test_gmap_eth_dev_bridge__bridge_new_mac_already_has_ipv6(void** state);
void test_gmap_eth_dev_bridge__bridge_new_mac_already_has_ipv4(void** state);
void test_gmap_eth_dev_bridge__bridge_ipv4_removed(void** state);
void test_gmap_eth_dev_bridge__bridge_ipv6_removed(void** state);
void test_gmap_eth_dev_bridge__bridge_ipv4_changes(void** state);
void test_gmap_eth_dev_bridge__bridge_ipv6_changes(void** state);
void test_gmap_eth_dev_bridge__bridge_bridging(void** state);
void test_gmap_eth_dev_bridge__bridge_no_bridging(void** state);
void test_gmap_eth_dev_bridge__bridge_late_dhcp_ip(void** state);
void test_gmap_eth_dev_bridge__bridge_late_dhcp_ipv6(void** state);
void test_gmap_eth_dev_bridge__bridge_late_bridging(void** state);
void test_gmap_eth_dev_bridge__bridge_late_no_bridging(void** state);

void test_gmap_eth_dev_bridge__ipv4_discoping_up(void** state);
void test_gmap_eth_dev_bridge__ipv6_discoping_up(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_up_autoip(void** state);
void test_gmap_eth_dev_bridge__ipv6_discoping_up_link_local(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_up_twice(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_down_exist_not_owned(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_down_exist_owned(void** state);
void test_gmap_eth_dev_bridge__ipv6_discoping_down_exist_owned(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_down_ip_does_not_exist(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_down_device_does_not_exist(void** state);
void test_gmap_eth_dev_bridge__ipv4_discoping_collision(void** state);
void test_gmap_eth_dev_bridge__ipv6_discoping_collision(void** state);

void test_gmap_eth_dev_bridge__bridge_changes_mac(void** state);
void test_gmap_eth_dev_bridge__bridge_notif_for_irrelevant_field(void** state);
void test_gmap_eth_dev_bridge__mac_query_while_ip_also_changed(void** state);
void test_gmap_eth_dev_bridge__ip_query_while_mac_also_changed(void** state);
void test_gmap_eth_dev_bridge__multiple_sockets_mac_change(void** state);

#ifdef __cplusplus
}
#endif

#endif
