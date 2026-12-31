/* updater.c -- the port's auto-updater.
 *
 * As soon as the game starts (while its start-up movie plays), a background thread asks GitHub for the latest release of
 * the port:
 *     https://api.github.com/repos/<UPDATE_REPO>/releases/latest
 * (only if the Vita is on Wi-Fi; otherwise nothing happens).  If its version tag is newer than PORT_VERSION, a Vita
 * pop-up asks whether to update.  On "Yes" that release's VPK is downloaded, with a progress bar.  The VPK is kept in
 * the repository (UPDATE_VPK_PATH, at the release's tag) and fetched through api.github.com: the Vita can make secure
 * connections to GitHub's own servers but not to the servers that hold release files (*.githubusercontent.com), tested
 * on a real Vita.
 *
 * Installing: the VPK is checked (it must contain eboot.bin and be this app: TITLE_ID in sce_sys/param.sfo) and
 * unpacked; then the game starts a small helper app that installs it with the Vita's own package installer, the way
 * VitaShell installs a VPK, and starts the game again (see install() and updater_helper.c).  A failed download or a
 * full memory card leaves the installed game as it was.  The game's data and saves (ux0:data/InfinityBladeII) are not
 * touched.
 *
 * Downloads go over HTTPS with the Vita checking GitHub's certificate, and only from this repository.  The Vita's own
 * list of trusted certificate authorities is too old for GitHub ("unknown CA"), so the current root certificates are
 * handed to it first (update_certs.h).
 *
 * Memory is short beside the game: the network is on only while something is asked or downloaded, and everything it
 * took goes back at once; the VPK is written to the card as it comes and unpacked from there in small pieces.
 *
 * NOTE_FILE says what happened, and how much memory was free. */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <psp2/appmgr.h>
#include <psp2/io/dirent.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/libssl.h>
#include <psp2/message_dialog.h>
#include <psp2/net/http.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>

#include "config.h"
#include "controls.h"
#include "iosloader.h"
#include "update_certs.h"
#include "update_promoter.h"
#include "update_util.h"
#include "updater.h"

#define API_URL "https://api.github.com/repos/" UPDATE_REPO "/releases/latest"
#define VPK_URL_FMT "https://api.github.com/repos/" UPDATE_REPO "/contents/" UPDATE_VPK_PATH "?ref=%s"
#define USER_AGENT "InfinityBladeIIVita/" PORT_VERSION
#define UPD_DIR DATA_PATH "/update"
#define UPD_FILE UPD_DIR "/download.tmp"
#define NOTE_FILE DATA_PATH "/update_log.txt"      /* the updater's own log: kept across restarts */
#define MARK_FILE DATA_PATH "/update_installed.txt" /* the tag of the update just installed */

#define NET_POOL (1024 * 1024)
#define SSL_POOL (300 * 1024)
#define HTTP_POOL (512 * 1024)
#define MAX_HEADER (32 * 1024) /* GitHub's download redirects have very long headers */
#define MAX_URL 4096           /* ...and long signed links to its file servers */
#define MAX_JSON (256 * 1024)
#define MAX_DOWNLOAD (64 * 1024 * 1024)
#define PIECE (64 * 1024)      /* a download or a copy goes in pieces of this */
#define MAX_SMALL (256 * 1024) /* the files read whole: head.bin, the helper app */
#define MAX_NEWS 4096

enum {
  ST_WAIT,        /* not started yet */
  ST_CHECKING,    /* the check thread is asking GitHub */
  ST_FOUND,       /* a newer version: ask when the moment is right */
  ST_ASKING,      /* "Update now?" is on screen */
  ST_STARTING,    /* the answer was yes: the progress bar comes up */
  ST_WORKING,     /* downloading / installing, progress bar on screen */
  ST_CLOSING,     /* the progress bar is closing */
  ST_TELLING,     /* the message that it could not comes up */
  ST_RESULT,      /* ... is on screen */
  ST_DONE         /* nothing more to do until the next start */
};

static volatile int state = ST_WAIT;
static char new_tag[40];
static char news[240];     /* the release's "What's new" list, for the pop-up */
static char mark_tag[40];  /* MARK_FILE: an update installed on an earlier start... */
static int mark_skip;      /* ...that did not take effect, and the player was told */
static int tell_failed;    /* ST_FOUND: tell the player the earlier update did not take effect */
static int asked;         /* the question was shown again after closing by itself */
static int style;         /* which way of writing the question (0 = with the list, 1 = list on one line, 2 = no list) */
static char vpk_url[256];

/* progress, written by the work thread, shown by the game's thread */
static volatile int work_pct, work_phase, work_done, work_ok;
static int shown_pct = -1, shown_phase = -1;
static char work_error[160];

/* ---- the updater's own log (update_log.txt, kept across restarts) ---- */

__attribute__((format(printf, 1, 2))) static void note(const char *fmt, ...) {
  char buf[700];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  ios_log("[update] %s", buf);
  SceUID fd = sceIoOpen(NOTE_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_APPEND, 0777);
  if (fd < 0)
    return;
  if (sceIoLseek(fd, 0, SCE_SEEK_END) > 64 * 1024) { /* keep it small */
    sceIoClose(fd);
    fd = sceIoOpen(NOTE_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    if (fd < 0)
      return;
  }
  sceIoWrite(fd, buf, (SceSize)strlen(buf));
  sceIoWrite(fd, "\n", 1);
  sceIoClose(fd);
}

/* what the Vita has left for the app, outside the game's own memory: the network and the package installer take theirs
 * there */
static void note_memory(const char *when) {
  SceKernelFreeMemorySizeInfo m;
  m.size = sizeof(m);
  if (sceKernelGetFreeMemorySize(&m) >= 0)
    note("free memory %s: %d KB", when, m.size_user / 1024);
}

/* MARK_FILE holds "<tag>" after an update was installed, "<tag> skip" once the
 * player was told that it did not take effect (so it is not offered again) */
static void read_mark(void) {
  mark_tag[0] = 0;
  mark_skip = 0;
  SceUID fd = sceIoOpen(MARK_FILE, SCE_O_RDONLY, 0);
  if (fd < 0)
    return;
  char buf[64];
  int n = sceIoRead(fd, buf, sizeof(buf) - 1);
  sceIoClose(fd);
  if (n <= 0)
    return;
  buf[n] = 0;
  int i = 0;
  while (i < (int)sizeof(mark_tag) - 1 && buf[i] && buf[i] != ' ' && buf[i] != '\n')
    mark_tag[i] = buf[i], i++;
  mark_tag[i] = 0;
  mark_skip = strstr(buf, "skip") != NULL;
}

static void write_mark(const char *tag, int skip) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s%s\n", tag, skip ? " skip" : "");
  SceUID fd = sceIoOpen(MARK_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  if (fd >= 0) {
    sceIoWrite(fd, buf, (SceSize)strlen(buf));
    sceIoClose(fd);
  }
}

/* after an update: what the helper app said, and remove it and the files */
static void remove_tree(const char *path);
static void clean_up(void) {
  char buf[16] = "";
  SceUID fd = sceIoOpen(UPD_RESULT_FILE, SCE_O_RDONLY, 0);
  if (fd >= 0) {
    int n = sceIoRead(fd, buf, sizeof(buf) - 1);
    sceIoClose(fd);
    buf[n > 0 ? n : 0] = 0;
    if (n > 0 && buf[n - 1] == '\n')
      buf[n - 1] = 0;
    sceIoRemove(UPD_RESULT_FILE);
    note("the update helper answered %s", buf);
  }
  remove_tree(UPD_PKG_DIR);
  remove_tree(UPD_HELPER_DIR);
  /* the helper app stays open in the background after starting the game:
   * close it first, then remove it (as VitaShell does with its updater) */
  sceAppMgrDestroyOtherApp();
  int r = upd_promoter_start();
  if (r >= 0) {
    r = scePromoterUtilityDeletePkg(UPD_HELPER_ID);
    upd_promoter_stop();
  }
  note("removing the update helper app: %08x", (unsigned)r);
}

/* ---- networking ---- */

static void *net_pool;
static int net_inited, netctl_inited, ssl_inited, http_inited, net_loaded, https_loaded;

/* ---- root certificates (update_certs.h), as PEM text ---- */
static int certs_loaded;

static void load_certs(void) {
  static SceHttpsData data[UPDATE_CERT_COUNT];
  static const SceHttpsData *list[UPDATE_CERT_COUNT];
  for (int i = 0; i < UPDATE_CERT_COUNT; i++) {
    data[i].ptr = (char *)cert_pem[i];
    data[i].size = (unsigned int)strlen(cert_pem[i]);
    list[i] = &data[i];
  }
  int r = sceHttpsLoadCert(UPDATE_CERT_COUNT, list, NULL, NULL);
  certs_loaded = r >= 0;
  if (r < 0)
    note("the root certificates could not be loaded (%08x)", (unsigned)r);
}

/* everything the network took goes back */
static void net_stop(void) {
  if (certs_loaded)
    sceHttpsUnloadCert();
  certs_loaded = 0;
  if (http_inited)
    sceHttpTerm();
  if (ssl_inited)
    sceSslTerm();
  if (netctl_inited)
    sceNetCtlTerm();
  if (net_inited)
    sceNetTerm();
  if (https_loaded)
    sceSysmoduleUnloadModule(SCE_SYSMODULE_HTTPS);
  if (net_loaded)
    sceSysmoduleUnloadModule(SCE_SYSMODULE_NET);
  http_inited = ssl_inited = netctl_inited = net_inited = https_loaded = net_loaded = 0;
  free(net_pool);
  net_pool = NULL;
}

/* 0 = online and ready; -1 = no Wi-Fi or the network could not start; net_stop() afterwards either way */
static int net_start(void) {
  int m = sceSysmoduleLoadModule(SCE_SYSMODULE_NET);
  if (m >= 0) {
    net_loaded = 1;
    m = sceSysmoduleLoadModule(SCE_SYSMODULE_HTTPS);
    https_loaded = m >= 0;
  }
  if (m < 0) {
    note("the network modules could not be loaded (%08x)", (unsigned)m);
    return -1;
  }
  net_pool = malloc(NET_POOL);
  if (!net_pool)
    return -1;
  SceNetInitParam p;
  p.memory = net_pool;
  p.size = NET_POOL;
  p.flags = 0;
  int r = sceNetInit(&p);
  if (r < 0 && r != (int)SCE_NET_ERROR_EBUSY) {
    note("sceNetInit failed (%08x)", (unsigned)r);
    return -1;
  }
  net_inited = r >= 0;
  r = sceNetCtlInit();
  netctl_inited = r >= 0;
  int st = 0;
  if (sceNetCtlInetGetState(&st) < 0 || st != SCE_NETCTL_STATE_CONNECTED) {
    note("the Vita is not online: no update check");
    return -1;
  }
  r = sceSslInit(SSL_POOL);
  if (r < 0 && r != (int)SCE_SSL_ERROR_ALREADY_INITED) {
    note("sceSslInit failed (%08x)", (unsigned)r);
    return -1;
  }
  ssl_inited = r >= 0;
  r = sceHttpInit(HTTP_POOL);
  if (r < 0 && r != (int)SCE_HTTP_ERROR_ALREADY_INITED) {
    note("sceHttpInit failed (%08x)", (unsigned)r);
    return -1;
  }
  http_inited = r >= 0;
  /* the Vita checks the server's certificate (who it really is), against its own
   * list plus the current root certificates */
  load_certs();
  sceHttpsEnableOption(SCE_HTTPS_FLAG_SERVER_VERIFY);
  return 0;
}

typedef struct {
  int tmpl, conn, req;
} http_req;

static void http_close(http_req *h) {
  if (h->req >= 0)
    sceHttpDeleteRequest(h->req);
  if (h->conn >= 0)
    sceHttpDeleteConnection(h->conn);
  if (h->tmpl >= 0)
    sceHttpDeleteTemplate(h->tmpl);
  h->req = h->conn = h->tmpl = -1;
}

/* GET url (following up to 5 redirects to other https addresses); on success
 * the response body can be read with sceHttpReadData(h->req).  *len = its size
 * (0 if not given).  0 = HTTP 200 */
static int http_open(const char *url, const char *accept, http_req *h, uint64_t *len) {
  static char cur[MAX_URL];
  snprintf(cur, sizeof(cur), "%s", url);
  h->tmpl = h->conn = h->req = -1;
  for (int hop = 0; hop < 6; hop++) {
    if (strncmp(cur, "https://", 8) != 0) {
      note("refusing a non-https address");
      return -1;
    }
    {
      const char *host = cur + 8, *end = strchr(host, '/');
      note("connecting to %.*s", (int)(end ? end - host : (int)strlen(host)), host);
    }
    h->tmpl = sceHttpCreateTemplate(USER_AGENT, SCE_HTTP_VERSION_1_1, SCE_TRUE);
    if (h->tmpl < 0) {
      note("sceHttpCreateTemplate failed (%08x)", (unsigned)h->tmpl);
      return -1;
    }
    sceHttpSetAutoRedirect(h->tmpl, 0); /* redirects are followed below, so each one is checked */
    sceHttpSetResponseHeaderMaxSize(h->tmpl, MAX_HEADER);
    sceHttpSetResolveTimeOut(h->tmpl, 10 * 1000 * 1000);
    sceHttpSetConnectTimeOut(h->tmpl, 15 * 1000 * 1000);
    sceHttpSetRecvTimeOut(h->tmpl, 30 * 1000 * 1000);
    h->conn = sceHttpCreateConnectionWithURL(h->tmpl, cur, SCE_TRUE);
    if (h->conn < 0) {
      note("sceHttpCreateConnectionWithURL failed (%08x)", (unsigned)h->conn);
      http_close(h);
      return -1;
    }
    h->req = sceHttpCreateRequestWithURL(h->conn, SCE_HTTP_METHOD_GET, cur, 0);
    if (h->req < 0) {
      note("sceHttpCreateRequestWithURL failed (%08x)", (unsigned)h->req);
      http_close(h);
      return -1;
    }
    if (accept)
      sceHttpAddRequestHeader(h->req, "Accept", accept, SCE_HTTP_HEADER_OVERWRITE);
    int r = sceHttpSendRequest(h->req, NULL, 0);
    if (r < 0) {
      int err = 0;
      unsigned int detail = 0;
      sceHttpsGetSslError(h->req, &err, &detail);
      note("request failed (%08x, ssl error %08x detail %08x)", (unsigned)r, (unsigned)err, detail);
      http_close(h);
      return -1;
    }
    int status = 0;
    sceHttpGetStatusCode(h->req, &status);
    if (status == 200) {
      unsigned long long l = 0;
      if (sceHttpGetResponseContentLength(h->req, &l) < 0)
        l = 0;
      *len = l;
      return 0;
    }
    if (status == 301 || status == 302 || status == 303 || status == 307 || status == 308) {
      char *hdr = NULL;
      unsigned int hl = 0;
      const char *val = NULL;
      unsigned int vl = 0;
      if (sceHttpGetAllResponseHeaders(h->req, &hdr, &hl) >= 0 &&
          sceHttpParseResponseHeader(hdr, hl, "Location", &val, &vl) >= 0 && vl > 0 && vl < sizeof(cur)) {
        static char next[MAX_URL];
        memcpy(next, val, vl);
        next[vl] = 0;
        http_close(h);
        snprintf(cur, sizeof(cur), "%s", next);
        continue;
      }
    }
    note("the server answered %d", status);
    if (status >= 300 && status < 400)
      note("(a redirect whose address could not be read)");
    http_close(h);
    return -1;
  }
  note("too many redirects");
  return -1;
}

/* the whole response in a malloc'ed, 0-terminated buffer */
static int http_get_text(const char *url, const char *accept, char **out) {
  http_req h;
  uint64_t len = 0;
  if (http_open(url, accept, &h, &len))
    return -1;
  char *buf = malloc(MAX_JSON + 1);
  int n = 0;
  if (!buf) {
    http_close(&h);
    return -1;
  }
  while (n < MAX_JSON) {
    int r = sceHttpReadData(h.req, buf + n, MAX_JSON - n);
    if (r < 0) {
      note("reading the answer failed (%08x)", (unsigned)r);
      free(buf);
      http_close(&h);
      return -1;
    }
    if (r == 0)
      break;
    n += r;
  }
  http_close(&h);
  buf[n] = 0;
  *out = buf;
  return n;
}

/* ---- files ---- */

static void make_dirs(const char *path) {
  char tmp[512];
  snprintf(tmp, sizeof(tmp), "%s", path);
  for (char *p = tmp + 5; *p; p++) /* skip "ux0:/" style prefixes */
    if (*p == '/') {
      *p = 0;
      sceIoMkdir(tmp, 0777);
      *p = '/';
    }
}

/* for small ones */
static int write_file(const char *path, const void *data, uint32_t len) {
  make_dirs(path);
  SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  if (fd < 0)
    return -1;
  int ok = sceIoWrite(fd, data, len) == (int)len;
  sceIoClose(fd);
  if (!ok)
    sceIoRemove(path);
  return ok ? 0 : -1;
}

static uint8_t *read_file(const char *path, uint32_t *len) {
  SceUID fd = sceIoOpen(path, SCE_O_RDONLY, 0);
  if (fd < 0)
    return NULL;
  int size = (int)sceIoLseek(fd, 0, SCE_SEEK_END);
  sceIoLseek(fd, 0, SCE_SEEK_SET);
  if (size <= 0 || size > MAX_SMALL) {
    sceIoClose(fd);
    return NULL;
  }
  uint8_t *buf = malloc((size_t)size);
  int got = buf ? sceIoRead(fd, buf, (SceSize)size) : -1;
  sceIoClose(fd);
  if (got != size) {
    free(buf);
    return NULL;
  }
  *len = (uint32_t)size;
  return buf;
}

/* ---- the check (background thread) ---- */

static int check_thread(SceSize args, void *argp) {
  (void)args;
  (void)argp;
  int found = 0;
  note("start: this is v%s", PORT_VERSION);
  /* did an update installed on an earlier start take effect? */
  read_mark();
  if (mark_tag[0] && !mark_skip)
    clean_up(); /* the first start after an update: remove the helper app */
  if (mark_tag[0] && !upd_version_newer(mark_tag, PORT_VERSION)) {
    note("the update to %s worked: this is now v%s", mark_tag, PORT_VERSION);
    sceIoRemove(MARK_FILE);
    mark_tag[0] = 0;
  } else if (mark_tag[0]) {
    note("the update to %s was installed earlier, but this is still v%s", mark_tag, PORT_VERSION);
  }
  note_memory("before the network");
  if (net_start() == 0) {
    note_memory("with it");
    char *json = NULL;
    if (http_get_text(API_URL, "application/vnd.github+json", &json) > 0) {
      if (upd_json_string(json, "tag_name", new_tag, sizeof(new_tag)) != 0) {
        note("GitHub's answer has no version (no release yet?)");
      } else if (!upd_version_newer(new_tag, PORT_VERSION)) {
        note("up to date (this is v%s, the latest release is %s)", PORT_VERSION, new_tag);
      } else if (!upd_tag_ok(new_tag)) {
        note("the latest release has an unusual tag: ignored");
      } else {
        /* its VPK, in the repository at that tag (its size comes with the download) */
        snprintf(vpk_url, sizeof(vpk_url), VPK_URL_FMT, new_tag);
        note("release %s is newer than v%s", new_tag, PORT_VERSION);
        found = 1;
        /* its "What's new" list, for the pop-up */
        char *body = malloc(MAX_NEWS);
        news[0] = 0;
        if (body && upd_json_text(json, "body", body, MAX_NEWS) == 0)
          upd_whats_new(body, news, sizeof(news), 5);
        free(body);
        /* the same update was installed before and did not take effect: do not loop */
        if (mark_tag[0] && !strcmp(mark_tag, new_tag)) {
          if (mark_skip) {
            note("not offering %s again: installing it did not take effect before", new_tag);
            found = 0;
          } else {
            tell_failed = 1;
          }
        }
      }
    }
    free(json);
  }
  net_stop();
  note_memory("after it");
  state = found ? ST_FOUND : ST_DONE;
  return sceKernelExitDeleteThread(0);
}

/* ---- download and install (background thread) ---- */

static void fail(const char *why) {
  snprintf(work_error, sizeof(work_error), "%s", why);
  note("%s", why);
}

static int download(const char *url, const char *path) {
  if (net_start()) {
    fail("Could not download.\nThe PS Vita is not online any more.");
    return -1;
  }
  http_req h;
  uint64_t len = 0;
  if (http_open(url, "application/vnd.github.raw+json", &h, &len)) {
    fail("Could not download.");
    return -1;
  }
  if (len > MAX_DOWNLOAD) {
    http_close(&h);
    fail("Could not download.\nThe update file is too big.");
    return -1;
  }
  make_dirs(path);
  SceUID fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  if (fd < 0) {
    http_close(&h);
    fail("Could not download.\nThe update file could not be saved on the memory card.");
    return -1;
  }
  uint8_t *buf = malloc(PIECE);
  uint64_t got = 0;
  int ok = buf != NULL;
  while (ok) {
    int r = sceHttpReadData(h.req, buf, PIECE);
    if (r < 0) {
      note("download interrupted (%08x)", (unsigned)r);
      ok = 0;
      break;
    }
    if (r == 0)
      break;
    if (sceIoWrite(fd, buf, (SceSize)r) != r) {
      ok = 0;
      fail("Could not download.\nThere is not enough free space on the memory card.");
      break;
    }
    got += (uint64_t)r;
    if (got > MAX_DOWNLOAD) {
      ok = 0;
      break;
    }
    if (len)
      work_pct = (int)(got * 80 / len);
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
  }
  free(buf);
  sceIoClose(fd);
  http_close(&h);
  if (len && got != len)
    ok = 0;
  if (!ok) {
    sceIoRemove(path);
    if (!work_error[0])
      fail("Could not download.\nThe connection was lost.");
    return -1;
  }
  note("downloaded %llu bytes", (unsigned long long)got);
  return 0;
}

/* Installing goes through the Vita's own package installer (the "promoter",
 * the same one VitaShell uses for a VPK): files written straight into
 * ux0:app/<TITLE_ID> are not what the Vita starts (tested), and a running app
 * cannot install a new version of itself.  So the new version is unpacked
 * into UPD_PKG_DIR, a tiny second app (updater_helper.c, shipped in the VPK as
 * app0:updater/) is installed, and after the game closes that app installs the
 * update and starts the game again.  The installer needs a package header
 * (head.bin) for each app: VitaShell made one for the game when it was
 * installed; it only depends on the TITLE_ID, so it is used again, and turned
 * into the helper's one (update_util.c). */
#define HEAD_BIN UPD_HEAD_BIN

static void remove_tree(const char *path) {
  SceUID d = sceIoDopen(path);
  if (d < 0) {
    sceIoRemove(path);
    return;
  }
  SceIoDirent e;
  memset(&e, 0, sizeof(e));
  while (sceIoDread(d, &e) > 0) {
    char sub[512];
    snprintf(sub, sizeof(sub), "%s/%s", path, e.d_name);
    if (SCE_S_ISDIR(e.d_stat.st_mode))
      remove_tree(sub);
    else
      sceIoRemove(sub);
    memset(&e, 0, sizeof(e));
  }
  sceIoDclose(d);
  sceIoRmdir(path);
}

/* the download, read from the card a piece at a time (upd_zip) */
static long read_at(void *file, uint32_t at, void *buf, uint32_t n) {
  return sceIoPread(*(SceUID *)file, buf, n, at);
}

typedef struct {
  SceUID fd; /* the file being written */
  int files, failed;
  uint64_t written, total;
} unpack_ctx;

/* every file of the VPK into UPD_PKG_DIR, a piece at a time */
static int unpack_one(void *ctx, const char *name, uint32_t size, const uint8_t *data, uint32_t n) {
  unpack_ctx *c = ctx;
  (void)size;
  if (!n) { /* a new file */
    char path[512];
    if (c->fd >= 0)
      sceIoClose(c->fd);
    snprintf(path, sizeof(path), UPD_PKG_DIR "/%s", name);
    make_dirs(path);
    c->fd = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    c->files++;
  }
  if (c->fd < 0 || (n && sceIoWrite(c->fd, data, n) != (int)n)) {
    note("could not write %s", name);
    c->failed = 1;
    return 1;
  }
  c->written += n;
  work_pct = 84 + (c->total ? (int)(c->written * 8 / c->total) : 0);
  sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
  return 0;
}

/* ---- what the player added (a trophy pack, manual pages) ----
 * an update replaces the whole app folder. Every release has its own trophies and manual, and those always win; only a
 * VPK without them (one built from the source alone) keeps the ones in the installed game: they are copied into the new
 * package first */

static int exists(const char *path) {
  SceIoStat st;
  return sceIoGetstat(path, &st) >= 0;
}

/* in pieces, never whole */
static int copy_file(const char *src, const char *dst) {
  SceUID in = sceIoOpen(src, SCE_O_RDONLY, 0);
  if (in < 0)
    return -1;
  make_dirs(dst);
  SceUID out = sceIoOpen(dst, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  uint8_t *buf = malloc(PIECE);
  int ok = out >= 0 && buf;
  while (ok) {
    int r = sceIoRead(in, buf, PIECE);
    if (r <= 0) {
      ok = r == 0;
      break;
    }
    for (int done = 0; ok && done < r;) {
      int w = sceIoWrite(out, buf + done, (SceSize)(r - done));
      if (w <= 0)
        ok = 0;
      else
        done += w;
    }
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
  }
  free(buf);
  sceIoClose(in);
  if (out >= 0)
    sceIoClose(out);
  if (!ok)
    sceIoRemove(dst);
  return ok ? 0 : -1;
}

/* one file, kept when the installed game has it and the new package doesn't;
 * -1 when it could not be written */
static int keep_one(const char *rel, int *kept) {
  char src[320], dst[512];
  snprintf(src, sizeof(src), "app0:%s", rel);
  snprintf(dst, sizeof(dst), UPD_PKG_DIR "/%s", rel);
  if (!exists(src) || exists(dst))
    return 0;
  if (copy_file(src, dst)) {
    note("could not keep %s", rel);
    return -1;
  }
  note("kept %s", rel);
  (*kept)++;
  return 0;
}

static int keep_extras(void) {
  int kept = 0, bad = 0;
  bad |= keep_one("sce_sys/trophy/" PORT_TROPHIES "_00/TROPHY.TRP", &kept); /* the loader's (dialogs.c) */
  /* manual pages only when the new version has no manual of its own, so two
   * manuals are never mixed */
  if (!bad && !exists(UPD_PKG_DIR "/sce_sys/manual")) {
    SceUID d = sceIoDopen("app0:sce_sys/manual");
    if (d >= 0) {
      SceIoDirent e;
      memset(&e, 0, sizeof(e));
      while (!bad && sceIoDread(d, &e) > 0) {
        if (!SCE_S_ISDIR(e.d_stat.st_mode)) {
          char rel[300];
          snprintf(rel, sizeof(rel), "sce_sys/manual/%s", e.d_name);
          bad |= keep_one(rel, &kept);
        }
        memset(&e, 0, sizeof(e));
      }
      sceIoDclose(d);
    }
  }
  note("kept %d file(s) of the installed game that the update has none of", kept);
  return bad;
}

static int install(const upd_zip *vpk) {
  /* is it really this app? */
  uint8_t *sfo = malloc(PIECE);
  uint32_t sl = 0, el = 0;
  char tid[16] = "";
  int ours = sfo && upd_zip_find(vpk, "sce_sys/param.sfo", sfo, PIECE, &sl) == 0 &&
             upd_sfo_string(sfo, sl, "TITLE_ID", tid, sizeof(tid)) == 0 && strcmp(tid, PORT_TITLE_ID) == 0;
  free(sfo);
  if (!ours) {
    fail("The downloaded file is not an update for this game.");
    return -1;
  }
  unpack_ctx uc = {-1, 0, 0, 0, 0};
  if (upd_zip_sizes(vpk, "eboot.bin", &el, &uc.total) || el < 1024) {
    fail("The downloaded update is incomplete.");
    return -1;
  }

  /* the head.bin made when the game was installed, and the helper app */
  uint32_t hl = 0, hel = 0, hsl = 0;
  uint8_t *head = read_file("app0:" HEAD_BIN, &hl);
  uint8_t *helper_head = NULL;
  uint8_t *helper_eboot = read_file("app0:updater/eboot.bin", &hel);
  uint8_t *helper_sfo = read_file("app0:updater/param.sfo", &hsl);
  int sums_ok = 0;
  if (head && (helper_head = malloc(hl)) != NULL) {
    /* both made for the right title ID: a copy installed by VitaShell from an
     * older VPK has the SDK's placeholder ID (HB0001-ABCD99999) in it, and the
     * Vita registers the app under that ID, so it cannot be found as the game */
    memcpy(helper_head, head, hl);
    if (upd_head_make(head, hl, PORT_TITLE_ID, &sums_ok) || upd_head_make(helper_head, hl, UPD_HELPER_ID, NULL)) {
      free(helper_head);
      helper_head = NULL;
    }
  }
  note("head.bin %u bytes (checksums %s), helper %u + %u bytes", head ? (unsigned)hl : 0u,
       helper_head ? (sums_ok ? "as expected" : "NOT as expected") : "unreadable", (unsigned)hel, (unsigned)hsl);
  if (!head || !helper_head || !helper_eboot || !helper_sfo) {
    free(head);
    free(helper_head);
    free(helper_eboot);
    free(helper_sfo);
    fail("This copy of the game cannot install updates by itself. Please install the update with VitaShell.");
    return -1;
  }

  /* the new version, unpacked */
  remove_tree(UPD_PKG_DIR);
  remove_tree(UPD_HELPER_DIR);
  int bad = upd_zip_each(vpk, unpack_one, &uc) != 0;
  if (uc.fd >= 0)
    sceIoClose(uc.fd);
  bad = bad || write_file(UPD_PKG_DIR "/" HEAD_BIN, head, hl);
  /* the helper app's package */
  bad = bad || write_file(UPD_HELPER_DIR "/eboot.bin", helper_eboot, hel) ||
        write_file(UPD_HELPER_DIR "/sce_sys/param.sfo", helper_sfo, hsl) ||
        write_file(UPD_HELPER_DIR "/" HEAD_BIN, helper_head, hl);
  free(head);
  free(helper_head);
  free(helper_eboot);
  free(helper_sfo);
  if (bad) {
    remove_tree(UPD_PKG_DIR);
    remove_tree(UPD_HELPER_DIR);
    fail(uc.failed ? "The update could not be written (is the memory card full?)." : "The downloaded update is damaged.");
    return -1;
  }
  note("unpacked %d files (%u KB) into " UPD_PKG_DIR, uc.files, (unsigned)(uc.written / 1024));
  /* the installed game is left as it is when this fails */
  if (keep_extras()) {
    remove_tree(UPD_PKG_DIR);
    remove_tree(UPD_HELPER_DIR);
    fail("The update could not be written (is the memory card full?).");
    return -1;
  }
  work_pct = 94;

  /* install the helper app */
  note_memory("before the package installer");
  int r = upd_promoter_start();
  if (r >= 0) {
    r = scePromoterUtilityPromotePkgWithRif(UPD_HELPER_DIR, 1);
    upd_promoter_stop();
  }
  note("installing the update helper: %08x", (unsigned)r);
  if (r < 0) {
    remove_tree(UPD_PKG_DIR);
    remove_tree(UPD_HELPER_DIR);
    snprintf(work_error, sizeof(work_error), "The update could not be installed (error %08X). Please install it with VitaShell.",
             (unsigned)r);
    note("%s", work_error);
    return -1;
  }
  return 0;
}

static int work_thread(SceSize args, void *argp) {
  (void)args;
  (void)argp;
  int ok = download(vpk_url, UPD_FILE) == 0;
  net_stop(); /* its memory is the package installer's now */
  if (ok) {
    work_phase = 1;
    work_pct = 82;
    SceUID fd = sceIoOpen(UPD_FILE, SCE_O_RDONLY, 0);
    long n = fd >= 0 ? (long)sceIoLseek(fd, 0, SCE_SEEK_END) : -1;
    upd_zip vpk = {read_at, &fd, n > 0 ? (uint32_t)n : 0};
    ok = install(&vpk) == 0;
    if (fd >= 0)
      sceIoClose(fd);
    if (ok)
      write_mark(new_tag, 0); /* the next start checks that it took effect */
    sceIoRemove(UPD_FILE);
  }
  work_pct = 100;
  work_ok = ok;
  work_done = 1;
  return sceKernelExitDeleteThread(0);
}

/* ---- pop-ups (the main thread; the loader's own: iosloader.h) ---- */

/* the update is unpacked and the helper app installed: start it (it installs the update and starts the game again) and
 * close. The game takes seconds to close, and when the Vita opens another app over one that is still there it asks the
 * player "The following application will close." (test of 25 Dec 2026). So the helper's small program takes the game's
 * place first (update.self), as the game does itself after its files are installed (setup.c), and starts the helper app:
 * it is gone at once, and nothing is asked, as when the helper starts the game again. It stands beside eboot.bin: the
 * Vita takes no program from a folder inside the app (8080201e, an invalid path) */
static void swap(void) {
  note("starting the update helper");
  ios_defaults_flush();
  ios_log_flush();
  int r = sceAppMgrLoadExec("app0:update.self", NULL, NULL);
  note("the small program can't take the game's place (%08x)", (unsigned)r); /* it doesn't come back when it can */
}
static void start_helper(void) {
  swap();
  note("the helper app is started from here");
  /* as VitaShell starts its updater app */
  sceAppMgrLaunchAppByUri(0xFFFFF, "psgm:play?titleid=" UPD_HELPER_ID);
  sceKernelExitProcess(0);
}

/* the question, written one of three ways: the Vita refuses some messages (error 80100A01, the pop-up never shows), and
 * it is then asked again more simply */
static void question(char *text, size_t size) {
  char what[sizeof(news) + 40] = "";
  if (!news[0] && style < 2)
    style = 2;
  if (style == 0) {
    snprintf(what, sizeof(what), "What's new:\n%s\n\n", news);
  } else if (style == 1) {
    /* the list on one line: "a, b, c." */
    char line[sizeof(news)];
    int n = 0;
    for (const char *p = news; *p && n < (int)sizeof(line) - 3;) {
      if (p[0] == '-' && p[1] == ' ')
        p += 2;
      while (*p && *p != '\n' && n < (int)sizeof(line) - 3)
        line[n++] = *p++;
      if (*p == '\n') {
        p++;
        if (*p)
          line[n++] = ',', line[n++] = ' ';
      }
    }
    line[n] = 0;
    snprintf(what, sizeof(what), "What's new: %s.\n\n", line);
  }
  /* Sony's own words, from the Vita's system files (patch_chk_plugin and topmenu_plugin) */
  snprintf(text, size, "A new version of the application is available.\nVersion %s\n\n%sDo you want to update now?",
           new_tag[0] == 'v' ? new_tag + 1 : new_tag, what);
}

/* a pop-up: its next state once it is up; the same state while it has to wait; ST_DONE when the Vita can't show it */
static void show(int kind, const char *text, int next) {
  int r = ios_popup(kind, text);
  if (r > 0)
    state = next;
  else if (r < 0) {
    note("the pop-up could not open (%08x)", (unsigned)r);
    state = ST_DONE;
  }
}

void updater_turn(void) {
  char text[512];
  int button, result;
  switch (state) {
  case ST_WAIT: {
    /* straight away, on the first turn: the check runs while the game loads, below the game's own threads */
    SceUID t = sceKernelCreateThread("ib_update_check", check_thread, 0x10000100 + 30, 0x8000, 0, 0, NULL);
    state = ST_CHECKING;
    if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0)
      state = ST_DONE;
    return;
  }

  case ST_FOUND:
    /* ask at once (over the start-up movie or a menu), but never in the middle of a fight or a cutscene */
    if (ib_busy())
      return;
    if (tell_failed) {
      /* installed on an earlier start, but this is still the old version */
      snprintf(text, sizeof(text),
               "The update to %s did not take effect.\n\nPlease install it with VitaShell:\ngithub.com/" UPDATE_REPO,
               new_tag);
      show(IOS_POPUP_OK, text, ST_RESULT);
      if (state == ST_RESULT)
        write_mark(new_tag, 1); /* told once: not offered again */
      return;
    }
    question(text, sizeof(text));
    show(IOS_POPUP_YES_NO, text, ST_ASKING);
    return;

  case ST_ASKING:
    if (!ios_popup_ended(&button, &result))
      return;
    if (result < 0 && style < 2) {
      /* the Vita refused the message: write it more simply */
      note("the Vita refused pop-up style %d (%08x): trying a simpler one", style, (unsigned)result);
      style++;
      state = ST_FOUND;
    } else if (button != SCE_MSG_DIALOG_BUTTON_ID_YES && button != SCE_MSG_DIALOG_BUTTON_ID_NO && !asked) {
      /* closed without an answer: ask once more */
      note("the question closed without an answer (result %08x, button %d): asking again", (unsigned)result, button);
      asked = 1;
      state = ST_FOUND;
    } else if (button != SCE_MSG_DIALOG_BUTTON_ID_YES) {
      note("the player chose not to update now (pop-up style %d, result %08x, button %d)", style, (unsigned)result,
           button);
      state = ST_DONE;
    } else {
      note("the player chose to update to %s (pop-up style %d)", new_tag, style);
      state = ST_STARTING;
    }
    return;

  case ST_STARTING: {
    show(IOS_POPUP_PROGRESS, "Downloading the application update file...", ST_WORKING);
    if (state != ST_WORKING)
      return;
    SceUID t = sceKernelCreateThread("ib_update_work", work_thread, 0x10000100 + 30, 0x8000, 0, 0, NULL);
    if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) {
      fail("The update could not start.");
      work_done = 1;
    }
    return;
  }

  case ST_WORKING:
    if (work_phase != shown_phase || work_pct != shown_pct) {
      int installing = work_phase != shown_phase && work_phase == 1;
      shown_phase = work_phase, shown_pct = work_pct;
      ios_popup_progress(shown_pct, installing ? "Installing...\nPlease wait.\nThe game will restart automatically." : NULL);
    }
    if (work_done) {
      /* the bar fills up and stays there while the game goes, so the game never shows again between the two */
      static uint64_t full;
      uint64_t now = sceKernelGetProcessTimeWide();
      if (work_ok && !full)
        full = now;
      if (work_ok && now - full < 1000000)
        return;
      if (work_ok)
        swap();
      ios_popup_close();
      state = ST_CLOSING;
    }
    return;

  case ST_CLOSING:
    if (!ios_popup_ended(&button, &result))
      return;
    if (work_ok)
      start_helper(); /* straight on: the progress bar said the game restarts */
    state = ST_TELLING;
    return;

  case ST_TELLING:
    snprintf(text, sizeof(text), "%s\n\nYou can keep playing this version. The game will offer the update again next time.",
             work_error);
    show(IOS_POPUP_OK, text, ST_RESULT);
    return;

  case ST_RESULT:
    if (ios_popup_ended(&button, &result))
      state = ST_DONE;
    return;

  default:
    return;
  }
}
