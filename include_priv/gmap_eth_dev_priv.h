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

#include <amxc/amxc_htable.h>
#if !defined(__GMAP_ETH_DEV_PRIV_H__)
#define __GMAP_ETH_DEV_PRIV_H__

#ifdef __cplusplus
extern "C" {
#endif

#include <stdio.h>
#include <stdlib.h>

#define GMAP_ETH_DEV_UNUSED __attribute__((unused))
#define ME "gmap-mod-ethernet-dev"

#include <amxc/amxc.h>


#include <amxp/amxp.h>
#include <amxp/amxp_expression.h>
#include <amxp/amxp_signal.h>
#include <amxp/amxp_slot.h>


#include <amxd/amxd_types.h>
#include <amxo/amxo.h>

#include <amxb/amxb_types.h>
#include <amxb/amxb_be_mngr.h>
#include <amxb/amxb_be.h>
#include <amxb/amxb_connect.h>

#include <gmap/gmap.h>
#include <gmap/gmap_devices_flags.h>


#include <debug/sahtrace.h>

#include "gmap_eth_dev_netlink.h"

#define GMAP_ETH_DEV_PRIVATE __attribute__((visibility("hidden")))
#define GMAP_DISCOVERY_SOURCE_BRIDGE "bridge"

int _gmap_eth_dev_main(int reason, amxd_dm_t* dm, amxo_parser_t* parser);

int GMAP_ETH_DEV_PRIVATE gmap_eth_dev_init(amxd_dm_t* dm, amxo_parser_t* parser);
void GMAP_ETH_DEV_PRIVATE gmap_eth_dev_cleanup(void);

amxd_dm_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_dm(void);
amxo_parser_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_parser(void);
amxb_bus_ctx_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_ctx(void);
amxc_var_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_config(void);
amxc_llist_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_interfaces(void);

/**
 *
 * @return of type @ref AMXC_VAR_ID_HTABLE, or NULL if not found.
 */
amxc_var_t* GMAP_ETH_DEV_PRIVATE gmap_eth_dev_get_interface(uint32_t index);

void GMAP_ETH_DEV_PRIVATE ip_macBytes2macString(const unsigned char* mac, char* mac_str);
bool GMAP_ETH_DEV_PRIVATE ip_device_is_reachable(const amxc_htable_t* device, uint32_t family_id, const char* address);
void GMAP_ETH_DEV_PRIVATE ip_verify_address(const char* key, uint32_t ip_family, const char* ipaddress);
void GMAP_ETH_DEV_PRIVATE ip_verify_addresses(const amxc_htable_t* device, uint32_t ip_family, const char* exclude_ip_address);

#ifdef __cplusplus
}
#endif

#endif // __GMAP_ETH_DEV_PRIV_H__
