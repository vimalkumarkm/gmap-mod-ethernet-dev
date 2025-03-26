# Disable the other submodules for this test to isolate discoping
MOCK_WRAP += gmap_eth_dev_bridgetable_new \
             gmap_eth_dev_dhcp_reader_new \
             gmap_eth_dev_neighbors_new \
             gmap_eth_dev_bridging_discovered \
             gmap_eth_dev_bridging_start_discovery


include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

include ../test_targets.mk
