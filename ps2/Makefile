EE_BIN = build/funkin-ps2.elf
EE_OBJS = src/main.o src/rhythm.o src/controller.o src/video.o
EE_LIBS = -lgskit -ldmakit -lpad

all: $(EE_BIN)

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
