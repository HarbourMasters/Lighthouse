#ifndef BUILD_H
#define BUILD_H

#include <libultraship/libultra.h>
#ifdef __cplusplus
extern "C" {
#endif
// Lighthouse Version information
extern const char gBuildVersion[];
extern const u16 gBuildVersionMajor;
extern const u16 gBuildVersionMinor;
extern const u16 gBuildVersionPatch;

extern const char gGitBranch[];
extern const char gGitCommitHash[];
extern const char gGitCommitTag[];
extern const char gGitRepo[];
extern const char gGitRepoUrl[];
extern const u8 gGitDirty;

extern const char* const gContributors[];
extern const int gContributorCount;
extern const char gBuildTeam[];
extern const char gBuildDate[];
extern const char gBuildMakeOption[];
#ifdef __cplusplus
}
#endif

#endif
