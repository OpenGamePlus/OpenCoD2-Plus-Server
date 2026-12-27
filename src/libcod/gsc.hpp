#ifndef _GSC_HPP_
#define _GSC_HPP_

#include "../qcommon/qcommon.h"
#include "../game/g_shared.h"

#define COD2_MAX_STRINGLENGTH MAX_STRING_CHARS

#include "libcod_client.h"

/* default stuff */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include <stdarg.h> // va_args
#include <unistd.h> //link, unlink, usleep
#include <dirent.h> // dir stuff
#include <stddef.h> // offsetof
#include <sys/stat.h> // fsize
#include <time.h>  // getsystemtime
#include <sys/time.h> // milliseconds
#include <ctype.h> // isdigit

#if LIBCOD_COMPILE_BOTS == 1
#include "gsc_bots.hpp"
#endif

#if LIBCOD_COMPILE_ENTITY == 1
#include "gsc_entity.hpp"
#endif

#if LIBCOD_COMPILE_EXEC == 1
#include "gsc_exec.hpp"
#endif

#if LIBCOD_COMPILE_GRAPH == 1
#include "gsc_graph.hpp"
#endif

#if LIBCOD_COMPILE_HTTP == 1
#include "gsc_http.hpp"
#endif

#if LIBCOD_COMPILE_JSON == 1
#include "gsc_json.hpp"
#endif

#if LIBCOD_COMPILE_LEVEL == 1
#include "gsc_level.hpp"
#endif

#if LIBCOD_COMPILE_MEMORY == 1
#include "gsc_memory.hpp"
#endif

#if LIBCOD_COMPILE_MYSQL == 1
#include "gsc_mysql.hpp"
#endif

#if LIBCOD_COMPILE_PLAYER == 1
#include "gsc_player.hpp"
#endif

#if LIBCOD_COMPILE_SQLITE == 1
#include "gsc_sqlite.hpp"
#endif

#if LIBCOD_COMPILE_UTILS == 1
#include "gsc_utils.hpp"
#endif

#if LIBCOD_COMPILE_WEAPONS == 1
#include "gsc_weapons.hpp"
#endif

#ifdef EXTRA_INCLUDES_INC
#include "extra/includes.hpp"
#endif

#define STACK_UNDEFINED VAR_UNDEFINED
#define STACK_OBJECT VAR_POINTER
#define STACK_STRING VAR_STRING
#define STACK_LOCALIZED_STRING VAR_ISTRING
#define STACK_VECTOR VAR_VECTOR
#define STACK_FLOAT VAR_FLOAT
#define STACK_INT VAR_INTEGER
#define STACK_INT64 VAR_INT64
#define STACK_CODEPOS VAR_CODEPOS
#define STACK_PRECODEPOS VAR_PRECODEPOS
#define STACK_FUNCTION VAR_FUNCTION
#define STACK_STACK VAR_STACK
#define STACK_ANIMATION VAR_ANIMATION
#define STACK_DEVELOPER_CODEPOS VAR_DEVELOPER_CODEPOS
#define STACK_INCLUDE_CODEPOS VAR_INCLUDE_CODEPOS
#define STACK_THREAD_LIST VAR_THREAD_LIST
#define STACK_THREAD_1 VAR_THREAD
#define STACK_THREAD_2 VAR_NOTIFY_THREAD
#define STACK_THREAD_3 VAR_TIME_THREAD
#define STACK_THREAD_4 VAR_CHILD_THREAD
#define STACK_STRUCT VAR_OBJECT
#define STACK_REMOVED_ENTITY VAR_DEAD_ENTITY
#define STACK_ENTITY VAR_ENTITY
#define STACK_ARRAY VAR_ARRAY
#define STACK_REMOVED_THREAD VAR_DEAD_THREAD

#define stackPushUndefined Scr_AddUndefined
#define stackPushBool Scr_AddBool
#define stackPushInt Scr_AddInt
#define stackPushInt64 Scr_AddInt64
#define stackPushFloat Scr_AddFloat
#define stackPushString Scr_AddString
#define stackPushVector Scr_AddVector
#define stackPushEntity Scr_AddEntity
#define stackPushArray Scr_MakeArray
#define stackPushArrayLast Scr_AddArray
#define stackPushObject Scr_AddObject

#ifndef Q_vsnprintf
int Q_vsnprintf(char *s0, size_t size, const char *fmt, va_list args);
#endif

int stackGetParamType(int param);
const char *stackGetParamTypeAsString(int param);

int stackGetParams(const char *params, ...);
void stackError(const char *format, ...);

// The longest string a script can hold: the engine's allocator ends the map at 64 KB
#define STACK_MAX_STRING 65000
bool stackStringFits(const char *text);
bool stackVariablesFit(size_t count);
bool stackHoldString(const char *text, unsigned int *id);
void stackPushHeldString(unsigned int id);

int stackGetParamInt(int param, int *value);
int stackGetParamInt64(int param, intptr_t *value);
int stackGetParamFunction(int param, int *value);
int stackGetParamString(int param, const char **value);
int stackGetParamConstString(int param, unsigned int *value);
int stackGetParamVector(int param, vec3_t value);
int stackGetParamFloat(int param, float *value);
int stackGetParamObject(int param, unsigned int *value);

xfunction_t Scr_GetCustomFunction(const char **fname, qboolean *fdev);
xmethod_t Scr_GetCustomMethod(const char **fname, qboolean *fdev);

uint64_t Sys_Milliseconds64(void);

extern dvar_t *sv_master[MAX_MASTER_SERVERS];
extern dvar_t *fs_library;
extern dvar_t *g_playerCollision;
extern dvar_t *g_playerEject;
extern dvar_t *sv_allowRcon;
extern dvar_t *sv_downloadMessage;
extern dvar_t *sv_fastDownload;
extern dvar_t *sv_cracked;
extern dvar_t *sv_kickbots;
extern dvar_t *jump_bounceEnable;
extern dvar_t *g_mantleBlockEnable;
extern dvar_t *g_fixedWeaponSpreads;
extern dvar_t *g_shotgun_spread_fix;
extern dvar_t *g_dropGrenadeOnDeath;
extern dvar_t *g_safePrecache;
extern dvar_t *g_reservedModels;
extern dvar_t *logErrors;
extern dvar_t *g_corpseHit;
extern dvar_t *g_spectateBots;
extern dvar_t *g_logPickup;
extern dvar_t *sv_botKickMessages;
extern dvar_t *sv_noAuthorize;
extern dvar_t *sv_challengeStateless;
extern dvar_t *sv_authorizeTimeout;
extern dvar_t *sv_limitLocalRcon;
extern dvar_t *sv_isLookingAtOnDemand;
extern dvar_t *sv_fastDownloadSpeed;
extern dvar_t *g_ambientSound;
extern dvar_t *g_fireFx;
extern dvar_t *g_smokeFx;
extern dvar_t *g_weatherFx;
extern dvar_t *g_fog;
extern dvar_t *fs_replaceStockMaps;
extern dvar_t *loc_loadLocalizedMods;
extern bool libcod_precaching;
extern bool libcod_unsafeBuiltins;
extern char consolePrefix[64];
extern char testClientName[];

void RegisterLibcodDvars();
int hook_findMap(const char *qpath, void **buffer);
bool SV_IsBannedIp(netadr_t adr);
void hook_ClientCommand(int clientNum);
bool Scr_RemoteCommandCallback(netadr_t from);
bool Scr_ProcessRemoteCommand();
bool ContainsMapCommand(const char *text);
void SV_ExecuteRemoteCommand(netadr_t from, const char *command);
void InitLibcodCallbacks();
void Libcod_SpawnServerConfigstrings();
void Libcod_MinimizeSysteminfo();
void Libcod_SetAuthorizationState(int challengeIndex, const char *state);
void Libcod_ConnectAuthorizationState(int clientNum, int challengeIndex);
const char *Libcod_CallbacksScript();
const char *Libcod_GametypesFolder();
int Libcod_LoadLevelScript(const char *mapname);
void Libcod_RegisterCallbackDvars();
void Libcod_LoadCallbacks();
void Libcod_PlayerEvent(const playerState_t *ps, int event, int eventParm);
void Libcod_EntityEvent(gentity_t *ent, int event, int eventParm);
void Libcod_Notify(gentity_t *ent, unsigned int stringValue, unsigned int paramcount);
void Libcod_QueueNotifyDebug(unsigned int objectId, unsigned int stringValue, VariableValue *top);
bool Libcod_MoverBlocked(gentity_t *check, gentity_t *pusher);
void Libcod_ClearMapItems();
bool Libcod_SkipMapEntity(const char *classname);
void Libcod_MapItemsCallbacks();
void Libcod_DPrintf(const char *message);
void Libcod_ResetCallbackGuards();
bool Libcod_SpamCallback(const char *type, netadr_t from);
void Libcod_RunCallbacksFrame();
void Libcod_ShutdownCallbacks();
void Libcod_InitLevel();
void Libcod_ShutdownLevel();
extern unsigned int libcodLevelGeneration;
void Scr_QueueErrorCallback(const char *message, const char *position);
void Scr_RunFrameCallbacks();
void Scr_ClientThinkCallbacks(client_t *cl, int oldButtons);
void SV_MasterHeartbeat_libcod(const char *hbname);
void SV_ResetPureClient_libcod(client_t *cl);
void SV_CalcPings_libcod( void );
void SV_CheckTimeouts_libcod( void );
void SV_BotUserMove_libcod(client_t *client);
void SV_ClientThink_libcod(client_t *cl, usercmd_t *cmd);
const char* NET_AdrToStringNoPort( netadr_t a );

void PM_ProjectVelocity(const float *velIn, const float *normal, float *velOut);
void SV_AddLibcodCommands();

// plusid.cpp: the Plus ID proven at connect; "" for a client without one
struct PlusIdBan
{
	char id[22];
	char reason[128];
	char by[64];
	char evidence[256];
	long long date;    // Unix time
	long long expires; // Unix time, 0 permanent
	int guid;          // 0 without one
	char ip[16];       // "" without one
};
const char *PlusId_CheckConnect(netadr_t from, char *userinfo, int challenge, int guid, char idOut[22], int *flagsOut);
// the live ban of an ID, local first; *listName is NULL for a local one, *appeal
// "" without one. Valid until the next call or list change
const PlusIdBan *PlusId_FindBan(const char *id, const char **listName, const char **appeal = NULL);
void PlusId_KickBanned();
const char *PlusId_FlagsForClient(int clientNum);
// ban dates as in the list format: "YYYY-MM-DD" (00:00 UTC) or "YYYY-MM-DDTHH:MM:SSZ", nothing else
bool PlusId_ParseTime(const char *text, long long *out);
void PlusId_FormatTime(long long t, bool dateOnly, char out[21]);
bool PlusId_AddressAccepted(netadr_t signedAdr, netadr_t from);
void PlusId_ClientConnected(int clientNum, const char *id, int flags);
void PlusId_ClientDropped(int clientNum);
const char *PlusId_ForClient(int clientNum);
int PlusId_Playtime(int clientNum);
int PlusId_FirstSeenAgo(int clientNum);
void PlusId_Frame();
void PlusId_Shutdown();
void PlusId_RegisterDvars();
void PlusId_SpawnServer();
void PlusId_AddCommands();
// shared helpers for plusid_lists.cpp; PlusId_ParseBan and the time functions are thread-safe
struct yyjson_val;
bool PlusId_ParseBan(yyjson_val *e, PlusIdBan *ban, bool shared);
void PlusId_Path(const char *name, char *path, size_t size);
bool PlusId_Replace(const char *tmp, const char *path);
// plusid_lists.cpp: the signed shared ban lists of sv_banLists
void PlusIdLists_RegisterDvars();
void PlusIdLists_Frame();
const PlusIdBan *PlusIdLists_Find(const char *id, const char **listName, const char **appeal);
void PlusIdLists_Status_f();
const char *SV_ModifyConfigstringIwdChkSum( client_t *client, int index );
VariableValue* Scr_GetValue(unsigned int param);

#endif
