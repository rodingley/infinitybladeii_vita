#ifndef CONFIG_H
#define CONFIG_H

/* the port's version: the auto-updater (updater.c) offers a GitHub release whose tag (e.g. "v1.0") is newer than this.
 * Keep VITA_VERSION in CMakeLists.txt in step ("01.00" = 1.0); cmake stops when they differ. */
#define PORT_VERSION "1.0.1"
#define PORT_TITLE_ID "INBL00002" /* = VITA_TITLEID in CMakeLists.txt */
#define PORT_TROPHIES "INFB00002" /* the trophy pack's own id (NP_COMMUNICATION_ID in CMakeLists.txt): never changed, or
                                   * trophies already earned would be lost */
#define UPDATE_REPO "rodingley/infinitybladeii_vita" /* where the releases are */
/* the VPK of each release, committed in the repository at that release's tag (the Vita cannot reach GitHub's release
 * file servers, only api.github.com) */
#define UPDATE_VPK_PATH "release/InfinityBladeII.vpk"

#define DATA_PATH "ux0:data/InfinityBladeII"

#endif
