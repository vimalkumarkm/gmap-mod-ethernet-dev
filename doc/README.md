## Basic overview

We give a high-level overview of what gmap-mod-ethernet-dev does. This leaves out many many many details in order to be able to serve as an overview.

From NetDev, gmap-mod-ethernet-dev can see something like this:

```
    NetDev.Link.eth1.BridgeTable.mac-00_E0_4C_36_10_E3
    NetDev.Link.eth1.BridgeTable.mac-00_E0_4C_36_10_E3.MACAddress=00:E0:4C:36:10:E3
    NetDev.Link.eth1.Index=11
```

With this information, gmap-mod-ethernet-dev knows a device exists with mac address 00:E0:4C:36:10:E3, which is on the port with netdev index 11.

So gmap-mod-ethernet-dev can create a gmap device with mac address 00:E0:4C:36:10:E3:

```
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.DiscoverySource=bridge
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.PhysAddress=00:E0:4C:36:10:E3
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.Tags=lan edev mac physical eth
```

In gmap, gmap-mod-ethernet-dev can look up which gmap device corresponds to which netdev index:

```
    Devices.Device.ethIntf-ETH1.NetDevIndex=11
```

So gmap-mod-ethernet-dev knows that the mac address 00:E0:4C:36:10:E3 belongs to gmap device with key "ethIntf-ETH1".
So gmap-mod-ethernet-dev can link in gmap the device with the port:

```
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.UDevice
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.UDevice.ethIntf-ETH1
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.UDevice.ethIntf-ETH1.Alias=ethIntf-ETH1
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.UDevice.ethIntf-ETH1.Type=ethernet
```

From DHCPv4, gmap-mod-ethernet-dev can learn the IP address and some DHCP options:

```
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.Chaddr=00:e0:4c:36:10:e3
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.IPv4Address
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.IPv4Address.1
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.IPv4Address.1.IPAddress=192.168.1.184
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.Option.5.Tag=55
    DHCPv4.Server.Pool.lan.Client.client-00:e0:4c:36:10:e3.Option.5.Value=0102060c0f1a1c79032128292a77f9fc11
```

Based on this information, gmap-mod-ethernet-dev can set the IP address in gmap and fill in some info learned from the DHCP options:
```
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.Tags=lan edev mac physical eth dhcp ipv4 ipv6
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.IPv4Address.1.Address=192.168.1.184
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.IPv4Address.1.AddressSource=DHCP
    Devices.Device.ID-b6c70c11-47d6-48bc-889e-e33677a09426.DHCPOption55=1,2,6,12,15,26,28,121,3,33,40,41,42,119,249,252,17
```
The above information can also arrive in any order. For example, the port (ethIntf-ETH1) might not exist while the NetDev BridgeTable entry already exists. In these cases, gmap-mod-ethernet-dev will fill in the information in gmap when it arrives.

## IPv6 reachability

For tracking whether an IPv6 address is reachable, we let NetDev track it as long as NetDev thinks
it's reachable. As soon as NetDev is not sure it's reachable, we let
[libdiscoping](https://gitlab.com/prpl-foundation/components/core/libraries/lib_discoping/)
take over tracking reachable.
libdiscoping will then periodically send NDP ICMPv6 Neighbor Discovery packets and listens
for replies (NDP ICMPv6 Neighbor Advertisement). When NetDev picks up again that an IPv6 address
is reachable, gmap-mod-ethernet-dev stops libdiscoping's tracking of the IPv6 address again.
Note that final decicion that an IPv6 address is down, is done by
libdiscoping and not by NetDev.

This is illustrated in the sequence diagram below:

```plantuml
@startuml sequence-startup
hide footbox
autoactivate on

== NetDev sees new IP ==
participant "amxp_timer"
linux -> NetDev : ip reachable

NetDev -> "gmap-mod-eth-dev" : notify ip reachable
deactivate NetDev

"gmap-mod-eth-dev" -> "libdiscoping" : mark_seen_network(ip)

"libdiscoping" -> "gmap-mod-eth-dev"  : callback ip is up

"gmap-mod-eth-dev" -> "gmap-server": set reachable(ip, true)
return
return
return

"gmap-mod-eth-dev" -> "libdiscoping" : disable periodic reverification of ip
return
deactivate "gmap-mod-eth-dev"

== NetDev stops seeing IP, so libdiscoping takes over ==

linux -> NetDev : ip stale

NetDev -> "gmap-mod-eth-dev" : notify ip stale
deactivate "NetDev"

"gmap-mod-eth-dev" -> "libdiscoping" : enable periodic reverification of ip
return

deactivate "gmap-mod-eth-dev"

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>timeblock timer timeout</font>

"libdiscoping" -> linux : send neighbor discovery
deactivate
deactivate

linux -> "libdiscoping": received neighbor advertisement packet
deactivate "libdiscoping"

== NetDev sees IP again ==

linux -> NetDev : ip reachable

NetDev -> "gmap-mod-eth-dev" : notify ip reachable
deactivate NetDev

"gmap-mod-eth-dev" -> "libdiscoping" : mark_seen_network(ip)
return

"gmap-mod-eth-dev" -> "libdiscoping" : disable periodic reverification of ip
return
deactivate "gmap-mod-eth-dev"

== IP goes down ==

linux -> NetDev : ip stale

NetDev -> "gmap-mod-eth-dev" : notify ip stale
deactivate "NetDev"

"gmap-mod-eth-dev" -> "libdiscoping" : enable periodic reverification of ip
return
deactivate "gmap-mod-eth-dev"

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>timeblock timer timeout</font>

"libdiscoping" -> linux : send neighbor discovery
deactivate
deactivate

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>request timer timeout</font>
"libdiscoping" -> linux : send neighbor discovery
deactivate "linux"
deactivate

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>request timer timeout</font>
"libdiscoping" -> linux : send neighbor discovery
deactivate "linux"
deactivate

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>request timer timeout</font>
"libdiscoping" -> linux : send neighbor discovery
deactivate "linux"
deactivate

"amxp_timer" -[#blue]> "libdiscoping": <font color=blue>request timer timeout</font>
"libdiscoping" -> "gmap-mod-eth-dev"  : callback ip is down

"gmap-mod-eth-dev" -> "gmap-server": set reachable(ip, false)
return

deactivate "libdiscoping"


@enduml
```
