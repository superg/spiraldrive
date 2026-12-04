# HD_AREA makes near calls into stock bank FD, so it cannot be left to the size-ordered placement
spiraldrive_add_payload("px-w5224a"
  LINK_OPTIONS "CLASSES(ECODE(0xFDEAE0-0xFDFFFF,0xFEF194-0xFEFFFF))" "SEGMENTS(HD_AREA(0xFDEAE0))" "NOOVERLAY"
  HEX_OPTIONS "H386" "RANGE(0xFDEAE0-0xFEFFFF)")
spiraldrive_add_image("px-w5224a" "MONT_104.bin" "mont-104.json" "px-w5224a")
