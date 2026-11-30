EE_BIN = build/funkin-ps2.elf
EE_OBJS = src/main.o src/rhythm.o
EE_LIBS = -ldebug

all: $(EE_BIN)

$(EE_BIN): $(EE_OBJS)
	@mkdir -p build
	$(EE_CC) -T$(EE_LINKFILE) $(EE_OPTFLAGS) -o $@ $(EE_OBJS) $(EE_LDFLAGS) $(EXTRA_LDFLAGS) $(EE_LIBS)

clean:
	rm -f $(EE_OBJS) $(EE_BIN)

.PHONY: all clean

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
