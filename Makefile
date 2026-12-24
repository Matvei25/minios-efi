CC = gcc
CFLAGS = -I/usr/include/efi -I/usr/include/efi/x86_64 -I/usr/include/efi/protocol \
         -fno-stack-protector -fpic -fshort-wchar -mno-red-zone \
         -DHAVE_USE_MS_ABI -ffreestanding -fno-builtin -Wall -O2
LDFLAGS = -nostdlib -znocombreloc -T /usr/lib/x86_64-linux-gnu/elf_x86_64_efi.lds \
          -shared -Bsymbolic /usr/lib/x86_64-linux-gnu/crt0-efi-x86_64.o \
          -L/usr/lib/x86_64-linux-gnu -lefi -lgnuefi
OBJCOPY_SECS = -O pei-x86-64 -j .text -j .sdata -j .data -j .rodata -j .dynamic \
               -j .dynsym -j .rel -j .rela -j .reloc

all: hello.efi minios.efi

hello.o: hello.c
	$(CC) $(CFLAGS) -c hello.c -o hello.o

hello.so: hello.o
	ld $(LDFLAGS) hello.o -o hello.so

hello.efi: hello.so fixpe.py
	objcopy $(OBJCOPY_SECS) hello.so hello.efi
	python3 fixpe.py hello.efi

minios.o: efi_term.c
	$(CC) $(CFLAGS) -c efi_term.c -o minios.o

minios.so: minios.o
	ld $(LDFLAGS) minios.o -o minios.so

minios.efi: minios.so fixpe.py
	objcopy $(OBJCOPY_SECS) minios.so minios.efi
	python3 fixpe.py minios.efi

esp: hello.efi minios.efi
	mkdir -p esp/EFI/BOOT
	cp hello.efi esp/EFI/BOOT/BOOTX64.EFI
	cp minios.efi esp/minios.efi

clean:
	rm -f hello.o hello.so hello.efi minios.o minios.so minios.efi

.PHONY: all clean esp
