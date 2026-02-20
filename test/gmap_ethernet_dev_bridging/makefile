MOCK_WRAP += gmap_eth_dev_get_ctx_netdev \
             gmap_ip_device_get_addresses \
             gmap_eth_dev_discoping_verify_all_ips \
             gmap_eth_dev_linker_link \
             gmap_eth_dev_linker_make_active \
             gmap_eth_dev_linker_make_inactive

include ../test_defines.mk

TARGET = run_test
SOURCES += $(wildcard ./*.c)
OBJECTS = $(addprefix $(OBJDIR)/,$(notdir $(SOURCES:.c=.o)))

include ../test_targets.mk
