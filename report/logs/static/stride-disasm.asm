
bin/kernel:     file format elf64-littleriscv


Disassembly of section .text:

ffffffffc0205030 <stride_init>:
ffffffffc0205030:	e508                	sd	a0,8(a0)
ffffffffc0205032:	e108                	sd	a0,0(a0)
ffffffffc0205034:	00053c23          	sd	zero,24(a0)
ffffffffc0205038:	00052823          	sw	zero,16(a0)
ffffffffc020503c:	8082                	ret
