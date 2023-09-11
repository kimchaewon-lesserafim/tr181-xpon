
TARGETS=tr181-xpon.odl tr181-xpon_ANI.odl tr181-xpon_EthernetUNI.odl

all: $(TARGETS)

RUN_CONTAINER := $(or $(and $(wildcard /.dockerenv),1),0)
M4_OPTS :=
M4_DEPS :=

ifeq ($(RUN_CONTAINER),1)
include ../makefile.inc
ifdef CONFIG_SAH_AMX_TR181_XPON_USE_NETDEV_COUNTERS
M4_OPTS := -DCONFIG_SAH_AMX_TR181_XPON_USE_NETDEV_COUNTERS=y
M4_DEPS := ../makefile.inc
endif
else
include $(STAGINGDIR)/components.config
M4_OPTS := -I$(STAGINGDIR)
M4_DEPS := $(STAGINGDIR)/components.config
endif

%.odl: %.odl.m4 $(M4_DEPS)
	m4 $(M4_OPTS) $< > $@

clean:
	rm -f $(TARGETS)

.PHONY: all clean
