MOCK_WRAP += gmap_eth_dev_bridge_collection_dhcpserver_available \
			 gmap_eth_dev_bridge_collection_bridgeport_available \
			 gmap_eth_dev_bridge_collection_bridging_available

include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

include ../test_targets.mk
