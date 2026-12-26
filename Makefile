CFLAGS=\
	-I. -Ignu-efi/inc \
	-DGNU_EFI_USE_MS_ABI=1 \
	-fpic -fshort-wchar -ffreestanding \
	-fno-stack-protector -fno-stack-check -maccumulate-outgoing-args \
	-Wall -m64 -mno-red-zone -march=x86-64 -mtune=generic

LDFLAGS=\
	-Bsymbolic -shared -nostdlib \
	-Lgnu-efi/x86_64/lib \
	-Lgnu-efi/x86_64/gnuefi \
	-T gnu-efi/gnuefi/elf_x86_64_efi.lds \
	gnu-efi/x86_64/gnuefi/crt0-efi-x86_64.o

FORMAT=efi-app-x86_64

all: insecbt.efi insecbt-hash.esl insecbt-cert.esl

%.o: %.c libgnuefi
	$(CC) $(CFLAGS) -c $< -o $@

%.so: %.o
	$(LD) $(LDFLAGS) $^ -lgnuefi -lefi -o $@

%-unsigned.efi: %.so
	objcopy -j .text -j .sdata -j .data -j .rodata -j .dynamic -j .dynsym -j .rel \
		-j .rela -j .rel.* -j .rela.* -j .reloc -O $(FORMAT) --subsystem=10 $^ $@

%.efi: %-unsigned.efi %.crt
	sbsign --key $*.key --cert $*.crt $< --output $@
	sbverify --list $@
	sbverify --cert $*.crt $@

%.crt:
	openssl req -new -x509 \
		-subj "/CN=DB_insecbt/" -days 3650 -nodes \
		-newkey rsa:2048 -sha256 \
		-keyout $*.key -out $*.crt

%-hash.esl: %.efi
	hash-to-efi-sig-list $^ $@

%-cert.esl: %.crt
	cert-to-efi-sig-list $< $@

.PRECIOUS: insecbt.crt

libgnuefi:
	make -C gnu-efi

run:
	mkdir -p hdd/
	cp insecbt.efi hdd/
	qemu-system-x86_64 \
		-m 1024 \
		-drive if=pflash,format=raw,unit=0,file=OVMF_CODE.fd,readonly=on \
		-drive if=pflash,format=raw,unit=1,file=OVMF_VARS.fd \
		-hda fat:rw:hdd \
		-hdb hdd.qcow2

clean:
	make -C gnu-efi clean
	rm -f insecbt.{o,so,efi,crt,key} *.esl
