/* Infinity Blade II (1.3.5) for the PS Vita: the game's own parts. The iOS loader (iOSLoader) does the rest. */
#include <stddef.h>

#include <psp2/ctrl.h>

#include "button_letters.h"
#include "config.h"
#include "controls.h"
#include "credit_layout.h"
#include "iosloader.h"
#include "menus.h"
#include "touch.h"
#include "tutorial_texts.h"
#include "updater.h"

_Static_assert(!__builtin_strcmp(CREDIT_VERSION, PORT_VERSION), "the credit says another version: run tools/make_credit.py");

/* analytics, Epic's game statistics (IPhoneHome), Facebook, Twitter, the store and iCloud: left out of the port (its
 * rules). Every method of these classes answers nothing at once */
static const char *const quiet[] = {
  "Flurry",          "Apsalar",        "IPhoneHome",    "FacebookImpl",   "FBSession",
  "FBSettings",      "FBAppCall",      "FBAppEvents",   "FBRequest",      "FBWebDialogs",
  "FTwitterSupport", "FStoreKitHelper", "VerificationController", "FCloudSupport", NULL,
};

/* the Vita's buttons as Sony would lay them out, each a finger on one of the game's own touch zones, whose place is read
 * live (controls.c). The spots here are only for when the zones can't be read. The left stick slashes and draws spells,
 * the right stick looks around, the D-pad is for the menus */
static const ios_button buttons[] = {
  {SCE_CTRL_LTRIGGER, 53, 511},  /* dodge or block left */
  {SCE_CTRL_RTRIGGER, 912, 518}, /* dodge or block right, and fast-forward in a cutscene */
  {SCE_CTRL_CROSS, 480, 272},    /* block or duck; tapped: a clash, "tap to continue", a circle or what is to be picked up */
  {SCE_CTRL_SQUARE, 50, 71},     /* the super move; drinks a potion */
  {SCE_CTRL_TRIANGLE, 915, 71},  /* magic */
  {SCE_CTRL_START, 480, 20},     /* pause */
  {SCE_CTRL_CIRCLE, 908, 499},   /* menus: back */
};

/* each as long as the game's own value (port rule: its file keeps its size) */
static const ios_setting settings[] = {
  /* 60 frames a second in place of 30: the game's two threads need 7 to 20 ms of a frame's 33 */
  {"Engine.Engine", "MaxSmoothedFrameRate", "60"},
  {"Engine.Client", "MinDesiredFrameRate", "60.000000"},
  /* port rule: what sells or goes online is left out. Each "true" becomes "0": the engine reads a setting's first word */
  {"SwordGame.SwordPauseMenuScene", "bShowChairStore", "0   "},
  {"SwordGame.SwordPauseMenuScene", "bEnableClashmob", "0   "}, /* online battles; their servers are gone */
  {"SwordGame.SwordPauseMenuScene", "bShowGameCenter", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowOnlineHelp", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowIBWebsite", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowRate", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowIBA", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowIB1", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowIB3", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowIBR", "0   "},
  {"SwordGame.SwordUserOptionsList", "bShowFacebook", "0   "},
  {"SwordGame.SwordBasePC", "bCanBuyGoldFromStore", "0   "}, /* buying gold with money */
};
/* the game's title: its words without "start", which the START button beside them says (menus.c: ib_menus_start) */
#define TITLE(lang, first, later) \
  {lang, "SwordTitleMenuScene", "StartGameBttnString", NULL, first, NULL}, \
  {lang, "SwordTitleMenuScene", "ContinueGameBttnString", NULL, later, NULL}
/* the pause menu's row of adverts: the buttons it is told to show, by names it has none of */
#define PAUSE "SwordGame.SwordPauseMenuScene"
static const ios_text texts[] = {
  {.section = PAUSE, .key = "ShowTopBttns", .old = "Book1Bttn", .value = "Book0None"},
  {.section = PAUSE, .key = "ShowTopBttns", .old = "IB1Bttn", .value = "IB0None"},
  {.section = PAUSE, .key = "ShowTopBttns", .old = "IB3Bttn", .value = "IB0None"},
  {.section = PAUSE, .key = "ShowTopBttns", .old = "SoundtrackBttn", .value = "SoundtrackNone"},
  {.section = PAUSE, .key = "ShowTopBttns", .old = "VoteBttn", .value = "VoteNone"},
  TITLE("INT", "Rebirth", "Rebirth %age%"),
  TITLE("FRA", "Renaissance", "Renaissance %age%"),
  TITLE("DEU", "Wiedergeburt", "Wiedergeburt %age%"),
  TITLE("ITA", "Rinascita", "Rinascita %age%"),
  TITLE("ESN", "Renacimiento", "Renacimiento %age%"),
  TITLE("POR", "Renascimento", "Renascimento %age%"),
  TITLE("BRA", "Renascimento", "Renascimento %age%"),
  TITLE("DUT", "Wedergeboorte", "Wedergeboorte %age%"),
  TITLE("SWE", "Återfödelse", "Återfödelse %age%"),
  TITLE("RUS", "Возрождение", "Возрождение %age%"),
  TITLE("JPN", "転生", "転生 %age%"),
  TITLE("KOR", "환생", "환생 %age%"),
  TITLE("CHN", "轮回", "轮回%age%"),
  TUTORIAL_TEXTS
};

/* the game's scripts, changed as they are read (never on the card), each only where the game's own bytes are found */
#define SG "CookedIPhone/SwordGame.xxx"
/* the options' "View Privacy Policy" (a web page) becomes "Found a bug? Tell rodi" (tools/tutorial_texts.txt): its row
 * calls OnDumpUnencryptedSaveFile in place of OnUpdateEpicPrivacyPolicy, a test of the makers' that nothing calls, which
 * ends with the game's own message, SwordPC.GenericPopupMessage(title, message). What it did before that is taken out;
 * the rest is filled with statements never reached, so the script keeps its length on the card (168 bytes) and in
 * memory (196, where each of its references takes 8 bytes, not 4) */
static const char bug_popup[] =
    "\x07\xc4\x00\x81\x2d\x00\xf0\x43\x00\x00\x16\x19\x01\x68\x37\x00\x00\x65\x00\x00\x00\x00\x00\x00"
    "\x1b\xe2\x15\x00\x00\x00\x00\x00\x00\x01\x5d\x43\x00\x00\x1f"
    "Discord: rodingley\n"
    "Instagram: @rodingley\n"
    "Send ux0:data/InfinityBladeII/log.txt"
    "\x00\x4a\x4a\x16\x06\xc4\x00\x00\xef\x43\x00\x00\x00\xef\x43\x00\x00\x00\xef\x43\x00\x00\x0b\x0b"
    "\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b"
    "\x0b\x0b\x0b";
_Static_assert(sizeof(bug_popup) == 168 + 1, "the script's own length");
/* the pause menu's ClashMob, greyed out: the online battles' servers are gone. Where SwordPauseMenuScene.InitMenuScene makes it
 * grey, it makes it hidden, its icon too ("Bg", set just before as bShowChairStore is 0). The rest is never reached: the
 * script keeps its length on the card (193 bytes) and in memory (265) */
static const char no_clashmob[] =
    "\x14\x19\x01\x44\x39\x00\x00\x0a\x00\x4d\xff\xff\xff\x00\x2d\x01\x4d\xff\xff\xff\x28\x14\x19\x01"
    "\x44\x39\x00\x00\x0a\x00\x4c\xff\xff\xff\x00\x2d\x01\x4c\xff\xff\xff\x27\x14\x2d\x35\x23\x01\x00"
    "\x00\x29\x01\x00\x00\x00\x01\x10\x25\x19\x00\x4d\x39\x00\x00\x09\x00\x73\x1f\x00\x00\x00\x01\x73"
    "\x1f\x00\x00\x27\x06\x88\x07\x00\x44\x39\x00\x00\x00\x44\x39\x00\x00\x00\x44\x39\x00\x00\x00\x44"
    "\x39\x00\x00\x00\x44\x39\x00\x00\x00\x44\x39\x00\x00\x00\x44\x39\x00\x00\x0b\x0b\x0b\x0b\x0b\x0b"
    "\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b"
    "\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b"
    "\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b\x0b"
    "\x0b";
_Static_assert(sizeof(no_clashmob) == 193 + 1, "the script's own length");
/* The tutorials' buttons are letters of the game's font, so the blue titles made them blue: they are to look like the hand and
 * the arrows beside them. SwordTutorialPopup.AddText makes its text with the class the game has for
 * lines of more than one colour (SwordDrawTextComposite), and its style 1, which the words put round a button
 * (tools/make_button_letters.py), is white. What is left out for it: a test's own setting (bDebugPosition, set again when
 * the page opens), two variables set to the 0 they have, and the thin font, which only the makers' test pages ask for. The
 * script keeps its length on the card (640 bytes) and in memory */
static const char button_colours[] =
    "\x98\x1e\x00\x00\x0b\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x00\x00\xea\x42\x00\x00\x0b\x00"
    "\x00\x00\x00\x00\x00\x1b\x4b\x2b\x00\x00\x00\x00\x00\x00\x4a\x16\x19\x35\xa2\x42\x00\x00\xa4\x42"
    "\x00\x00\x00\x00\x00\xea\x42\x00\x00\x49\x00\x77\x05\x00\x00\x00\x1b\xd2\x2b\x00\x00\x00\x00\x00"
    "\x00\x1b\xb6\x1d\x00\x00\x00\x00\x00\x00\x1f\x54\x75\x74\x6f\x72\x69\x61\x6c\x00\x35\x82\x42\x00"
    "\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42\x00\x00\x1f\x53\x77\x6f\x72\x64\x54\x75\x74\x6f\x72\x69"
    "\x61\x6c\x00\x16\x16\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x00\x00\xea\x42\x00\x00\xc7\x00"
    "\x00\x00\x00\x00\x00\x1b\x65\x33\x00\x00\x00\x00\x00\x00\x35\xb5\xfd\xff\xff\x3f\xfb\xff\xff\x00"
    "\x00\x35\x7e\x42\x00\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42\x00\x00\x35\xb3\xfd\xff\xff\x3f\xfb"
    "\xff\xff\x00\x00\x35\x7e\x42\x00\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42\x00\x00\x35\xb4\xfd\xff"
    "\xff\x3f\xfb\xff\xff\x00\x00\x35\x7e\x42\x00\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42\x00\x00\x35"
    "\xb2\xfd\xff\xff\x3f\xfb\xff\xff\x00\x00\x35\x7e\x42\x00\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42"
    "\x00\x00\x4a\x16\x0f\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00\xea\x42\x00\x00\x09\x00"
    "\x5f\x05\x00\x00\x00\x01\x5f\x05\x00\x00\x38\x3f\x35\x71\x42\x00\x00\x73\x42\x00\x00\x00\x00\x10"
    "\x00\xe7\x42\x00\x00\x01\xbe\x42\x00\x00\x14\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00"
    "\xea\x42\x00\x00\x0a\x00\x6d\x05\x00\x00\x00\x2d\x01\x6d\x05\x00\x00\x2d\x35\x6f\x42\x00\x00\x73"
    "\x42\x00\x00\x00\x00\x10\x00\xe7\x42\x00\x00\x01\xbe\x42\x00\x00\x19\x35\xa2\x42\x00\x00\xa4\x42"
    "\x00\x00\x00\x00\x00\xea\x42\x00\x00\x31\x00\x00\x00\x00\x00\x00\x1b\xd4\x2b\x00\x00\x00\x00\x00"
    "\x00\x35\x6e\x42\x00\x00\x73\x42\x00\x00\x00\x00\x10\x00\xe7\x42\x00\x00\x01\xbe\x42\x00\x00\x4a"
    "\x16\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x00\x00\xea\x42\x00\x00\x2a\x00\x00\x00\x00\x00"
    "\x00\x1b\xcd\x2b\x00\x00\x00\x00\x00\x00\x26\x35\x6e\x42\x00\x00\x73\x42\x00\x00\x00\x00\x10\x26"
    "\x01\xbe\x42\x00\x00\x4a\x16\x0f\x19\x35\xa2\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00\xea\x42\x00"
    "\x00\x09\x00\x69\x05\x00\x00\x00\x01\x69\x05\x00\x00\x24\x02\x0f\x35\x13\xfe\xff\xff\x60\xfb\xff"
    "\xff\x00\x00\x35\x9e\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00\xea\x42\x00\x00\x1e\x00\x00\x80\x3f"
    "\x0f\x35\x12\xfe\xff\xff\x60\xfb\xff\xff\x00\x00\x35\x9e\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00"
    "\xea\x42\x00\x00\x1e\x00\x00\x80\x3f\x0f\x35\x9c\x42\x00\x00\xa4\x42\x00\x00\x00\x01\x00\xea\x42"
    "\x00\x00\x35\x7a\x42\x00\x00\x87\x42\x00\x00\x00\x00\x00\xec\x42\x00\x00\x00\xe7\x42\x00\x00\x00"
    "\xe7\x42\x00\x00\x00\xe7\x42\x00\x00\x00\xe7\x42\x00\x00\x0b\x0b";
_Static_assert(sizeof(button_colours) == 640 + 1, "the script's own length");
static const ios_file_patch patches[] = {
  /* the pause menu is drawn without its mask (SwordPauseMenuScene's bClipScene, the only menu with one: all it does is
   * keep an iPad's side bars clear). The engine draws a mask into the stencil of one framebuffer and tests it in another
   * with the same depth buffer (0x56a29c), but the screen's is vitaGL's own: nothing passed, and the menu was up but
   * couldn't be seen */
  {SG, 0x372643, 0x00019201, 0x00019200},
  /* no "rate this game" and no adverts for the other games and the books, which come up by themselves before the title:
   * SwordPC.OpenTitleMenu's jump past them is always taken (its bytecode's "jump if not" becomes "jump") */
  {SG, 0x22bed1, 0x8202f307, 0x8202f306},
  {SG, 0x3cb753, 0x23a1, 0x2290}, /* the function's name in the options' own list */
  {.file = SG, .at = 0x3cda91, .old = 0x8100c407, .longer = bug_popup, .n = 168},
  /* the pages about the updates of 2012 and 2013 ("ContentPack_1" to "_3": friends, ClashMob, iOS 5.1) are never shown:
   * SwordPC.DoShowContentPackInfo shows the next one while the last it showed is below 3, now below 0. The room the port's
   * words need or leave is taken from them. (Setting "LastTutorialContent" to 3 isn't enough: this version keeps the last one
   * in "LastTutorialContent2", so a page came up after Rebirth) */
  {SG, 0x22af79, 0xa516032c, 0xa516002c},
  {.file = SG, .at = 0x370037, .old = 0x8406fc07, .longer = no_clashmob, .n = 193},
  {.file = SG, .at = 0x399c95, .old = 0x000005c6, .longer = button_colours, .n = 640},
  /* the Vita's buttons as letters of the game's fonts */
  BUTTON_LETTER_PATCHES
};

/* what the port reads of the 1.3.5 app; the iPad's pictures, the icons and the code signature stay in the IPA (the same
 * files as tools/send_data.py) */
static const char *const ipa_needs[] = {
  "Info.plist",   "IPhoneTOC*.txt",       "CookedIPhone/",         "Engine/",     "*.mp3",       "*.m4v",
  "Default.png",  "Default-568h@2x.png",  "Default-Landscape.png", "Startup.png", "MapLoad.png", "BlackSquare.png",
  NULL,
};
static const char *const must_have[] = {
  "Info.plist", "IPhoneTOC.txt", "CookedIPhone/SwordGame.xxx", "CookedIPhone/Textures.tfc", "Default.png", NULL,
};

static const ios_port infinity_blade_2 = {
  .title = "Infinity Blade II",
  .data_dir = "ux0:data/InfinityBladeII",
  .ipa_name = "InfinityBladeII.ipa",
  .bundle_id = "com.chairentertainment.IB2",
  .version = "1.3.5",
  .ipa_needs = ipa_needs,
  .must_have = must_have,
  .app_dir = "Payload/SwordGame.app",
  .exe_name = "SwordGame",
  /* the executable isn't PIE: its pointers to move, made by iOSLoader/tools/make_rebase.py with
   * tools/rebase_baseline.json */
  .rebase = "app0:rebase_1.3.5.bin",
  .quiet_classes = quiet,
  /* "PS Vita port by rodi - v<version>" on the start-up picture and movie, in the game's own font (tools/make_credit.py) */
  .credit = "app0:credit.png",
  .credit_on = "Default.png",
  .credit_x = CREDIT_X,
  .credit_y = CREDIT_Y,
  .buttons = buttons,
  .n_buttons = sizeof(buttons) / sizeof(buttons[0]),
  .swipe_stick = IOS_LEFT_STICK, /* slashes */
  .look_stick = IOS_RIGHT_STICK, /* looks around */
  .settings_file = "CookedIPhone/Coalesced_",
  .settings = settings,
  .n_settings = sizeof(settings) / sizeof(settings[0]),
  .settings_key = ib_settings_key,
  .texts = texts,
  .n_texts = sizeof(texts) / sizeof(texts[0]),
  .texts_room = {"Tutorial", "ContentPack_"},
  .file_patches = patches,
  .n_file_patches = sizeof(patches) / sizeof(patches[0]),
  .texture_edits = button_pages,
  .n_texture_edits = sizeof(button_pages) / sizeof(button_pages[0]),
  .vsync_interval = 1, /* 60 a second, a new frame every screen refresh */
  .msaa = 2, /* measured at the first enemy, with the tower behind him: 58 to 59 frames a second, against 53 to 54 with
                4x, and the edges look the same enlarged four times */
  .pause_x = 480,
  .pause_y = 20,
  .cpus = 3,      /* the engine then draws on a thread of its own (render_thread.c) */
  .movie_mb = 16, /* its movies are 960x640: the player asks for 1, 3 and 12 MB */
  .after_load = ib_controls_install,
  .poll = ib_controls_poll,
  .button_spot = ib_button_spot,
  .pause_spot = ib_pause_spot,
  .look_spot = ib_look_spot,
  .draw_area = ib_draw_area,
  .paused = ib_paused,
  .busy = ib_busy,
  .sticks_rest = ib_sticks_rest,
  .tap = ib_menus_tap,
  .finger = ib_menus_finger,
  .sign = "app0:start.png", /* the START button on the game's title (tools/make_start_button.py) */
  .sign_at = ib_menus_start,
  .frame_at = ib_menus_frame,
  .frame_color = 0x6cdeff, /* the game's light blue (menus.c) */
#ifdef HAVE_TROPHIES
  .trophies = PORT_TROPHIES, /* the game's achievements (achievements.c) without its two online ones */
  .n_trophies = 49,
#endif
  .turn = updater_turn, /* new versions from GitHub (updater.c) */
};

int main(void) { ios_run(&infinity_blade_2); }
