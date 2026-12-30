# make: SNEJEMPLO.BIN, para la carpeta /SAROO/BIN de la tarjeta / for the card's /SAROO/BIN folder
# make NUMERO='"#192168001050#"': llama a esa direccion en vez de a la de la pagina /directa
CFLAGS = -m2 -Os -std=c99 -ffreestanding -fno-builtin -Wall -Wno-parentheses $(if $(NUMERO),-DNUMERO='$(NUMERO)')
SNEJEMPLO.BIN: inicio.S main.c ../saturnet_vs.c ../saturnet_p2.c ../saturnet_vs.h ../saturnet_p2.h enlaza.ld
	sh-elf-gcc $(CFLAGS) -nostdlib -nostartfiles -T enlaza.ld -o /tmp/snejemplo.elf inicio.S main.c ../saturnet_vs.c ../saturnet_p2.c -lgcc
	sh-elf-objcopy -O binary /tmp/snejemplo.elf $@
