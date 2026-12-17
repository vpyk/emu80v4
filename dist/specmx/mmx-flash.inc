# MMX. В STD виден банк 0, в MX линии D0–D3 регистра страниц задают A15–A18.
SpecialistSystemFlash stdRom
stdRom.image = @MMX_IMAGE
ifndef MMX_WRITE
  stdRom.readOnly = yes
endif

AddrSpaceMapper mxRom = 16
mxRom.page =  0, &stdRom, 0x00000
mxRom.page =  1, &stdRom, 0x08000
mxRom.page =  2, &stdRom, 0x10000
mxRom.page =  3, &stdRom, 0x18000
mxRom.page =  4, &stdRom, 0x20000
mxRom.page =  5, &stdRom, 0x28000
mxRom.page =  6, &stdRom, 0x30000
mxRom.page =  7, &stdRom, 0x38000
mxRom.page =  8, &stdRom, 0x40000
mxRom.page =  9, &stdRom, 0x48000
mxRom.page = 10, &stdRom, 0x50000
mxRom.page = 11, &stdRom, 0x58000
mxRom.page = 12, &stdRom, 0x60000
mxRom.page = 13, &stdRom, 0x68000
mxRom.page = 14, &stdRom, 0x70000
mxRom.page = 15, &stdRom, 0x78000
