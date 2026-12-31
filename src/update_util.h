/* update_util.h -- the parts of the auto-updater that do not touch the Vita
 * (so they can be tested on a computer): reading GitHub's answer, comparing
 * versions, reading param.sfo and unzipping. */
#ifndef UPDATE_UTIL_H
#define UPDATE_UTIL_H

#include <stdint.h>

/* 1 if the release tag (e.g. "v1.2" or "1.2.1") is newer than our version
 * (e.g. "1.0"); 0 if not or if the tag is not a version number */
int upd_version_newer(const char *tag, const char *ours);

/* the string value of "key" in a JSON text (first one found); 0 = found */
int upd_json_string(const char *json, const char *key, char *out, int outlen);

/* like upd_json_string, but a long value is cut to fit instead of failing, and
 * \r, \n, \t and \uXXXX escapes are turned into text (UTF-8); 0 = found */
int upd_json_text(const char *json, const char *key, char *out, int outlen);

/* the "What's new" list of a release description (markdown): the bullet lines
 * ("- ..." or "* ...") under a heading or line containing "What's new" (any
 * case, with or without the apostrophe), cleaned of markdown and turned into
 * "- item" lines, at most max_items of them, cut to fit outlen.
 * 0 = found (out holds the list); -1 = no such list (out is empty) */
int upd_whats_new(const char *body, char *out, int outlen, int max_items);

/* 1 if a release tag is safe to put in an address (letters, digits, . - _ only) */
int upd_tag_ok(const char *tag);

/* a value from a param.sfo (e.g. "TITLE_ID"); 0 = found */
int upd_sfo_string(const uint8_t *sfo, uint32_t len, const char *key, char *out, int outlen);

/* zip files (a .vpk is a zip), read a piece at a time wherever they are (at: from the start; how many bytes came), so one
 * never has to fit in memory: about 150 KB of it is used while a file is unpacked, none after */
typedef struct {
  long (*read)(void *file, uint32_t at, void *buf, uint32_t n);
  void *file;
  uint32_t len;
} upd_zip;
#define UPD_ZIP_MAX_FILE (64 * 1024 * 1024)
/* a file of the zip, `size` bytes unpacked: first with n = 0 (it starts), then its contents piece by piece; anything but
 * 0 stops */
typedef int (*upd_zip_fn)(void *ctx, const char *name, uint32_t size, const uint8_t *data, uint32_t n);
/* every file of the zip (folders are skipped) to fn. Names are checked: no "..", no absolute paths; so are lengths and
 * CRCs, once a file is through.  -1 = the zip is broken, or what fn stopped with */
int upd_zip_each(const upd_zip *z, upd_zip_fn fn, void *ctx);
/* the unpacked size of the file called `name`, and of all of them together; 0 = found */
int upd_zip_sizes(const upd_zip *z, const char *name, uint32_t *its, uint64_t *all);
/* the contents of a small file, called `name`, into out; 0 = found and whole */
int upd_zip_find(const upd_zip *z, const char *name, uint8_t *out, uint32_t max, uint32_t *len);

/* SHA-1 of data */
void upd_sha1(const uint8_t *data, uint32_t len, uint8_t out[20]);

/* head.bin: the package header the Vita's installer needs (VitaShell makes one
 * when it installs a VPK).  Turns a head.bin (the installed game's) into the
 * one for title_id (9 characters): content ID "EP9000-<title_id>_00-0000000000000000"
 * (the installer registers the app under that ID) and the header's checksums
 * made again.  *was_ok = 1 if the checksums of the original were right (so they
 * are computed the right way).  0 = done, -1 = not a head.bin */
int upd_head_make(uint8_t *head, uint32_t len, const char *title_id, int *was_ok);

#endif
