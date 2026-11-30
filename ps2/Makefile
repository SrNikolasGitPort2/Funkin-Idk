EE_BIN = build/funkin-ps2.elf
EE_OBJS = src/main.o src/rhythm.o src/chart.o src/controller.o src/video.o src/audio.o src/audsrv_irx.o

EE_INCS += -I$(PS2DEV)/gsKit/include -I$(PS2SDK)/ports/include
EE_LDFLAGS += -L$(PS2DEV)/gsKit/lib -L$(PS2SDK)/ports/lib
EE_LIBS = -lgskit -ldmakit -lpad -laudsrv -lpatches

all: $(EE_BIN)

src/audsrv_irx.o: $(PS2SDK)/iop/irx/audsrv.irx
	$(PS2SDK)/bin/bin2o $< $@ audsrv_irx

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
