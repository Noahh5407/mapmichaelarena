ifeq ($(strip $(DEVKITARM)),)
$(error Set DEVKITARM. Install devkitPro with the 3ds-dev package group)
endif
include $(DEVKITARM)/3ds_rules

TARGET  := map-michael-arena
ARCH    := -march=armv6k -mtune=mpcore -mfloat-abi=hard -mtp=soft
CFLAGS  := -Wall -O3 -mword-relocations -ffunction-sections $(ARCH) -D__3DS__ -I$(CTRULIB)/include
LDFLAGS := -specs=3dsx.specs $(ARCH)
SOURCES := source/main.c source/game.c source/gfx.c source/audio.c source/wav.c
OBJECTS := $(SOURCES:.c=.o)
DEPSDIR := .

all: $(TARGET).3dsx

%.o: %.c source/game.h source/gfx.h source/audio.h source/wav.h
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJECTS)
	$(CC) $(LDFLAGS) $(OBJECTS) -L$(CTRULIB)/lib -lctru -lm -o $@

$(TARGET).smdh:
	smdhtool --create "Map Michael Arena" "Retro one-on-one fighter" "Map Michael" meta/icon.png $@

$(TARGET).3dsx: $(TARGET).elf $(TARGET).smdh romfs/music.wav
	3dsxtool $< $@ --smdh=$(TARGET).smdh --romfs=romfs

# installable version; needs bannertool and makerom on the PATH
cia: $(TARGET).cia

banner.bnr: meta/banner.png meta/banner.wav
	bannertool makebanner -i meta/banner.png -a meta/banner.wav -o $@

icon.icn: meta/icon.png
	bannertool makesmdh -s "Map Michael Arena" -l "Retro one-on-one fighter" -p "Map Michael" -i $< -o $@

$(TARGET).cia: $(TARGET).elf banner.bnr icon.icn meta/app.rsf romfs/music.wav
	makerom -f cia -o $@ -target t -exefslogo -elf $(TARGET).elf -rsf meta/app.rsf -banner banner.bnr -icon icon.icn

clean:
	rm -f $(OBJECTS) $(TARGET).elf $(TARGET).smdh $(TARGET).3dsx $(TARGET).cia banner.bnr icon.icn
