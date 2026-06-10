CONTIKI_PROJECT = wsn-final-project

all: $(CONTIKI_PROJECT)

CONTIKI = ../..

TARGET = sky
MAKE_NET = MAKE_NET_NULLNET

CFLAGS += -DPROJECT_CONF_H=\"project-conf.h\"

# Change these two lines when flashing each mote:
# Base station: IS_BASE=1, NODE_ID=1
# Sensor nodes: IS_BASE=0, NODE_ID=2/3/4
CFLAGS += -DIS_BASE=1
CFLAGS += -DNODE_ID=1

include $(CONTIKI)/Makefile.include
