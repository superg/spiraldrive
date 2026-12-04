# bank F3 is erased in the stock image, and every call into stock code goes through a far bridge, constants live there too
spiraldrive_add_payload("px-760a"
  LINK_OPTIONS "CLASSES(ECODE(0xF30000-0xF3FFFF),HCONST(0xF30000-0xF3FFFF))" "NOOVERLAY"
  HEX_OPTIONS "H386" "RANGE(0xF30000-0xF3FFFF)")
# the PX-755A firmware is the same image as the PX-760A firmware
spiraldrive_add_image("px-760a" "eme_107.bin" "eme-107.json" "px-760a")
spiraldrive_add_image("px-755a" "ess_108.bin" "ess-108.json" "px-760a")
