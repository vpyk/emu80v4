# MMX. В STD виден банк 0, в MX линии D0–D3 регистра страниц задают A15–A18.
SpecialistSystemFlash stdRom
stdRom.image = @MMX_IMAGE
ifndef MMX_WRITE
  stdRom.readOnly = yes
endif

AddrSpaceSlicer mxRom = &stdRom, 0x8000
mxRom.defaultPage = 0
