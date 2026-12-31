/* button_letters.h -- the Vita's buttons as letters of the game's fonts, made by tools/make_button_letters.py */
#include "iosloader.h"

static const ios_texture_edit button_pages[] = {
  {256, 256, 0x297938d2, "app0:letters/int_1.png", 63, 77},
  {256, 256, 0x900b18da, "app0:letters/int_3.png", 0, 0},
  {256, 256, 0x653706b3, "app0:letters/rus_1.png", 201, 26},
  {256, 256, 0x29620e77, "app0:letters/rus_2.png", 0, 133},
  {256, 256, 0x41402b95, "app0:letters/jpn_1.png", 184, 68},
  {256, 256, 0x68e9f47b, "app0:letters/jpn_7.png", 172, 203},
  {256, 256, 0x530739c3, "app0:letters/jpn_22.png", 0, 157},
  {256, 256, 0x9c722f9d, "app0:letters/kor_1.png", 0, 75},
  {256, 256, 0xeb7113ac, "app0:letters/kor_4.png", 0, 205},
  {256, 256, 0x4fb83e87, "app0:letters/kor_9.png", 192, 0},
  {256, 256, 0x41137792, "app0:letters/kor_10.png", 193, 205},
  {256, 256, 0x04a650d9, "app0:letters/kor_20.png", 191, 0},
  {256, 256, 0x0d08466d, "app0:letters/kor_21.png", 72, 0},
  {512, 512, 0xade89fa2, "app0:letters/chn_3.png", 0, 255},
};
#define BUTTON_LETTER_PATCHES \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x1999, .old = 0x00000090, .longer = "\x64\x00\x00\x00\x4e\x00\x00\x00\x6d\x00\x00\x00\x33\x00\x00\x00\x01\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x19c3, .old = 0x000000c6, .longer = "\x40\x00\x00\x00\x82\x00\x00\x00\x6d\x00\x00\x00\x33\x00\x00\x00\x01\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x1984, .old = 0x00000078, .longer = "\x40\x00\x00\x00\xb6\x00\x00\x00\x36\x00\x00\x00\x33\x00\x00\x00\x01\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x19ae, .old = 0x000000aa, .longer = "\x78\x00\x00\x00\xb6\x00\x00\x00\x36\x00\x00\x00\x33\x00\x00\x00\x01\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x214f, .old = 0x00000066, .longer = "\x01\x00\x00\x00\x01\x00\x00\x00\x36\x00\x00\x00\x33\x00\x00\x00\x03\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x19d8, .old = 0x000000ce, .longer = "\x39\x00\x00\x00\x01\x00\x00\x00\x36\x00\x00\x00\x33\x00\x00\x00\x03\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_INT.xxx", .at = 0x1aaa, .old = 0x000000a8, .longer = "\x71\x00\x00\x00\x01\x00\x00\x00\x36\x00\x00\x00\x33\x00\x00\x00\x03\x03\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0xe69, .old = 0x0000001c, .longer = "\x43\x00\x00\x00\x86\x00\x00\x00\x63\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0xe93, .old = 0x00000038, .longer = "\x01\x00\x00\x00\xb5\x00\x00\x00\x63\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0x1109, .old = 0x000000b8, .longer = "\xa7\x00\x00\x00\x86\x00\x00\x00\x32\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0x111e, .old = 0x000000d1, .longer = "\x65\x00\x00\x00\xb5\x00\x00\x00\x32\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0x16dc, .old = 0x00000019, .longer = "\x98\x00\x00\x00\xb5\x00\x00\x00\x32\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0x16f1, .old = 0x00000033, .longer = "\xcb\x00\x00\x00\xb5\x00\x00\x00\x32\x00\x00\x00\x2e\x00\x00\x00\x02\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_RUS.xxx", .at = 0xa64, .old = 0x00000064, .longer = "\xca\x00\x00\x00\x1b\x00\x00\x00\x32\x00\x00\x00\x2e\x00\x00\x00\x01\x02\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x20b7, .old = 0x0000005a, .longer = "\x74\x00\x00\x00\x9e\x00\x00\x00\x5e\x00\x00\x00\x2c\x00\x00\x00\x16\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x20e1, .old = 0x00000088, .longer = "\x01\x00\x00\x00\xc2\x00\x00\x00\x5e\x00\x00\x00\x2c\x00\x00\x00\x16\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x232d, .old = 0x00000016, .longer = "\x60\x00\x00\x00\xcb\x00\x00\x00\x30\x00\x00\x00\x2c\x00\x00\x00\x16\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x2342, .old = 0x00000020, .longer = "\x91\x00\x00\x00\xcb\x00\x00\x00\x30\x00\x00\x00\x2c\x00\x00\x00\x16\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x2381, .old = 0x0000004e, .longer = "\xc2\x00\x00\x00\xcb\x00\x00\x00\x30\x00\x00\x00\x2c\x00\x00\x00\x16\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x23ff, .old = 0x000000b9, .longer = "\xb9\x00\x00\x00\x45\x00\x00\x00\x30\x00\x00\x00\x2c\x00\x00\x00\x01\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_JPN.xxx", .at = 0x2414, .old = 0x000000ca, .longer = "\xad\x00\x00\x00\xcc\x00\x00\x00\x30\x00\x00\x00\x2c\x00\x00\x00\x07\x00\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x1ed3, .old = 0x00000039, .longer = "\x49\x00\x00\x00\x01\x00\x00\x00\x53\x00\x00\x00\x27\x00\x00\x00\x15\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x1efd, .old = 0x0000006a, .longer = "\x9d\x00\x00\x00\x01\x00\x00\x00\x53\x00\x00\x00\x27\x00\x00\x00\x15\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x215e, .old = 0x00000001, .longer = "\x01\x00\x00\x00\x4c\x00\x00\x00\x2b\x00\x00\x00\x27\x00\x00\x00\x01\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x2173, .old = 0x00000017, .longer = "\x01\x00\x00\x00\xce\x00\x00\x00\x2b\x00\x00\x00\x27\x00\x00\x00\x04\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x21b2, .old = 0x0000006e, .longer = "\xc1\x00\x00\x00\x01\x00\x00\x00\x2b\x00\x00\x00\x27\x00\x00\x00\x09\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x2539, .old = 0x000000a5, .longer = "\xc2\x00\x00\x00\xce\x00\x00\x00\x2b\x00\x00\x00\x27\x00\x00\x00\x0a\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_KOR.xxx", .at = 0x28ff, .old = 0x00000048, .longer = "\xc0\x00\x00\x00\x01\x00\x00\x00\x2b\x00\x00\x00\x27\x00\x00\x00\x14\x01\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x3344, .old = 0x0000003a, .longer = "\x88\x00\x00\x00\x00\x01\x00\x00\x6e\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x336e, .old = 0x0000005d, .longer = "\x01\x00\x00\x00\x01\x01\x00\x00\x6e\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x35ba, .old = 0x000000cf, .longer = "\x70\x00\x00\x00\x34\x01\x00\x00\x37\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x35cf, .old = 0x00000001, .longer = "\xa8\x00\x00\x00\x34\x01\x00\x00\x37\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x360e, .old = 0x00000058, .longer = "\x01\x00\x00\x00\x35\x01\x00\x00\x37\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x36a1, .old = 0x0000002c, .longer = "\x39\x00\x00\x00\x68\x01\x00\x00\x37\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21}, \
  {.file = "CookedIPhone/Startup_LOC_CHN.xxx", .at = 0x375e, .old = 0x00000001, .longer = "\x71\x00\x00\x00\x68\x01\x00\x00\x37\x00\x00\x00\x33\x00\x00\x00\x03\x04\x00\x00\x00", .n = 21},
