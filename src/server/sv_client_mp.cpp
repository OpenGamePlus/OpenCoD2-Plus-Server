#include "../qcommon/qcommon.h"
#include "../qcommon/netchan.h"
#if defined(COD2_PLUS) && !defined(_WIN32)
#include "sv_www_plus.h"
#endif

/*
=================
SV_DelayDropClient
=================
*/
void SV_DelayDropClient( client_t *drop, const char *reason )
{
	assert(drop);
	assert(reason);
	assert(drop->state != CS_FREE);

	if ( drop->state == CS_ZOMBIE )
	{
		return; // already dropped
	}

	if ( drop->dropReason == NULL )
	{
		drop->dropReason = reason;
	}
}

/*
=================
SV_FindFreeTempBanSlot
=================
*/
unsigned int SV_FindFreeTempBanSlot()
{
	unsigned int oldestSlot;
	unsigned int banSlot;

	oldestSlot = 0;

	for ( banSlot = 0; banSlot < MAX_TEMPBAN_SLOTS; banSlot++ )
	{
		if ( !svs.tempBans[banSlot].guid )
			return banSlot;

		if ( svs.tempBans[banSlot].banTime < svs.tempBans[oldestSlot].banTime )
			oldestSlot = banSlot;
	}

	return oldestSlot;
}

/*
=================
SV_BanGuidBriefly
=================
*/
void SV_BanGuidBriefly( int guid )
{
	unsigned int slot;

	slot = SV_FindFreeTempBanSlot();

	svs.tempBans[slot].guid = guid;
	svs.tempBans[slot].banTime = svs.time;
}

/*
=================
SV_IsBannedGuid
=================
*/
bool SV_IsBannedGuid( int guid )
{
	bool banned;
	char *file;
	const char *token;
	const char *text;

	if ( !guid )
		return false;

	if ( FS_ReadFile(BAN_LIST_NAME, (void **)&file) < 0 )
		return false;

	text = file;
	banned = false;

	while ( 1 )
	{
		token = Com_Parse(&text);

		if ( !token[0] )
			break;

		if ( atoi(token) == guid )
		{
			banned = true;
			break;
		}

		Com_SkipRestOfLine(&text);
	}

	FS_FreeFile(file);

	return banned;
}

/*
=================
SV_IsTempBannedGuid
=================
*/
bool SV_IsTempBannedGuid( int guid )
{
	unsigned int banSlot;

	if ( !guid )
		return false;

	for ( banSlot = 0; banSlot < MAX_TEMPBAN_SLOTS; ++banSlot )
	{
		if ( svs.tempBans[banSlot].guid == guid
		        && (float)(svs.time - svs.tempBans[banSlot].banTime) <= (float)(sv_kickBanTime->current.decimal * 1000.0) )
		{
			return true;
		}
	}

	return false;
}

/*
=================
SV_FX_GetVisibility

How much the smoke between two points lets through. The 1.3 dedicated server
(0x8090afa) calls FX_GetServerVisibility (0x8133c18), which multiplies the
visibility of each blocker in an array (0x8a53d00, 20 bytes each: origin,
radius squared, visibility) that crosses the segment, and returns 1 for an
empty array or a segment shorter than fx_visMinTraceDist. Only the client adds
blockers, while it draws the smoke particles; a dedicated server never runs
the effects, so the array stays empty and the answer is always 1, as here.
=================
*/
float SV_FX_GetVisibility( const vec3_t start, const vec3_t end )
{
	return 1.0;
}

/*
==================
SV_FreeClientScriptPers
Free client .pers array
==================
*/
void SV_FreeClientScriptPers()
{
	client_t *cl;
	int i;

	for ( i = 0, cl = svs.clients; i < sv_maxclients->current.integer; i++, cl++ )
	{
		if ( cl->state < CS_CONNECTED )
			continue;

		SV_FreeClientScriptId(cl);
		cl->scriptId = Scr_AllocArray();
	}
}

/*
=================
SV_BanClient
=================
*/
void SV_BanClient( client_t *cl )
{
	int file;
	char cleanName[64];

	assert(cl);

	if ( cl->netchan.remoteAddress.type == NA_LOOPBACK )
	{
		SV_SendServerCommand(NULL, SV_CMD_CAN_IGNORE, "%c \"EXE_CANNOTKICKHOSTPLAYER\"", 101);
		return;
	}

	if ( !cl->guid )
	{
		Com_Printf("Can't ban user, GUID is 0\n");
		return;
	}

	if ( SV_IsBannedGuid(cl->guid) )
	{
		Com_Printf("This GUID (%i) is already banned\n", cl->guid);
		return;
	}

	if ( FS_FOpenFileByMode(BAN_LIST_NAME, &file, FS_APPEND) < 0 )
		return;

	I_strncpyz(cleanName, cl->name, sizeof(cleanName));
	I_CleanStr(cleanName);

	FS_Printf(file, "%i %s\r\n", cl->guid, cleanName);
	FS_FCloseFile(file);

	SV_DropClient(cl, "EXE_PLAYERKICKED");
	cl->lastPacketTime = svs.time;
}

/*
=================
SV_UnbanClient
=================
*/
void SV_UnbanClient( const char *name )
{
	int nameLen;
	char *file;
	int fileSize;
	int unban;
	char cleanName[64];
	char *line;
	const char *token;
	char *text;
	int found;

	fileSize = FS_ReadFile(BAN_LIST_NAME, (void **)&file);

	if ( fileSize < 0 )
		return;

	I_strncpyz(cleanName, name, sizeof(cleanName));
	I_CleanStr(cleanName);
	nameLen = &cleanName[strlen(cleanName) + 1] - &cleanName[1];
	found = 0;
	text = file;

	while ( 1 )
	{
		line = text;
		token = Com_Parse((const char **)&text);

		if ( !token[0] )
			break;

		while ( text[0] && text[0] <= ' ' )
			++text;

		unban = !I_strnicmp(text, cleanName, nameLen) && (text[nameLen] == 13 || text[nameLen] == 10);
		Com_SkipRestOfLine((const char **)&text);

		if ( unban )
		{
			++found;
			memmove((unsigned char *)line, (unsigned char *)text, fileSize - (text - file) + 1);
			fileSize -= text - line;
			text = line;
		}
	}

	FS_WriteFile(BAN_LIST_NAME, file, fileSize);
	FS_FreeFile(file);

	if ( found )
		Com_Printf("unbanned %i user(s) named %s\n", found, cleanName);
	else
		Com_Printf("no banned user has name %s\n", cleanName);
}

/*
=================
SV_UserinfoChanged

Pull specific info from a newly changed userinfo string
into a more C friendly form.
=================
*/
void SV_UserinfoChanged( client_t *cl )
{
	const char	*val;
	int		i;
	char	*in, *out;

	// name for C code
	Q_strncpyz( cl->name, Info_ValueForKey (cl->userinfo, "name"), sizeof(cl->name) );

	// a line break would split the name's line in getstatus and in logs
	for ( in = out = cl->name; *in; in++ )
	{
		if ( (unsigned char)*in >= ' ' )
		{
			*out++ = *in;
		}
	}
	*out = 0;

	// rate command

	// if the client is on the same subnet as the server and we aren't running an
	// internet public server, assume they don't need a rate choke
	if ( Sys_IsLANAddress( cl->netchan.remoteAddress ) && com_dedicated->current.integer != 2 )
	{
		cl->rate = 99999;	// lans should not rate limit
	}
	else
	{
		val = Info_ValueForKey (cl->userinfo, "rate");
		if (strlen(val))
		{
			i = atoi(val);
			cl->rate = i;
			if (cl->rate < 1000)
			{
				cl->rate = 1000;
			}
			else if (cl->rate > 90000)
			{
				cl->rate = 90000;
			}
		}
		else
		{
			cl->rate = 5000;
		}
	}

	// snaps command
	val = Info_ValueForKey (cl->userinfo, "snaps");
	if (strlen(val))
	{
		i = atoi(val);
		if ( i < 1 )
		{
			i = 1;
		}
		else if ( i > 30 )
		{
			i = 30;
		}
		cl->snapshotMsec = 1000/i;
	}
	else
	{
		cl->snapshotMsec = 50;
	}

	// the server can impose its own rate and snapshot rate on every client
	if ( g_forceRate->current.integer )
	{
		cl->rate = g_forceRate->current.integer < 1000 ? 1000 : g_forceRate->current.integer;
	}

	if ( g_forceSnaps->current.integer )
	{
		cl->snapshotMsec = 1000 / g_forceSnaps->current.integer;
	}

	// voice command
	val = Info_ValueForKey (cl->userinfo, "cl_voice");
	cl->sendVoice = atoi(val) > 0;
	if ( cl->rate < 5000 )
		cl->sendVoice = 0;

	// wwwdl command
	val = Info_ValueForKey (cl->userinfo, "cl_wwwDownload");
	cl->wwwOk = atoi(val) > 0;
}

#if LIBCOD_COMPILE_RATELIMITER == 1
/*
=================
SV_ChallengeIsRetry

Records an address that asks for a challenge and tells if it asked in the last
10 seconds. A real client asks again every 3 seconds, a flood of made-up
addresses almost never repeats one.
=================
*/
static bool SV_ChallengeIsRetry( netadr_t from )
{
	static struct
	{
		unsigned int ip;
		int time;
	} recent[1 << 16];
	unsigned int ip;

	memcpy( &ip, from.ip, sizeof( ip ) );

	auto *entry = &recent[( ip * 2654435761u ) >> 16];
	bool retry = entry->ip == ip && svs.time - entry->time < 10000;

	entry->ip = ip;
	entry->time = svs.time;

	return retry;
}
#endif

/*
=================
SV_ResolveAuthorizeServer

Returns false when the authorize server's address can't be resolved
=================
*/
static bool SV_ResolveAuthorizeServer()
{
	// a changed authorize server is resolved again
	if ( sv_authorizeServer->modified || sv_authorizePort->modified )
	{
		memset( &svs.authorizeAddress, 0, sizeof( svs.authorizeAddress ) );
		sv_authorizeServer->modified = false;
		sv_authorizePort->modified = false;
	}

	// look up the authorize server's IP
	if ( !svs.authorizeAddress.ip[0] && svs.authorizeAddress.type != NA_BAD )
	{
		Com_Printf( "Resolving %s\n", sv_authorizeServer->current.string );
		if ( !NET_StringToAdr( sv_authorizeServer->current.string, &svs.authorizeAddress ) )
		{
			Com_Printf( "Couldn't resolve address\n" );
			return false;
		}
		svs.authorizeAddress.port = BigShort( sv_authorizePort->current.integer );
		Com_Printf( "%s resolved to %i.%i.%i.%i:%i\n", sv_authorizeServer->current.string,
		            svs.authorizeAddress.ip[0], svs.authorizeAddress.ip[1],
		            svs.authorizeAddress.ip[2], svs.authorizeAddress.ip[3],
		            (unsigned short)BigShort( svs.authorizeAddress.port ) );
	}

	return true;
}

#ifdef LIBCOD
// LAN addresses (unless net_lanauthorize) and sv_noAuthorize skip the authorize server
static bool SV_NeedsAuthorize( netadr_t from )
{
	return !sv_noAuthorize->current.boolean && ( net_lanauthorize->current.boolean || !Sys_IsLANAddress( from ) );
}

/*
=================
SV_ChallengeFromCookie

New: a connect whose challenge left the table, as a flood of made-up
addresses turns it over, but which is signed for this address, gets a slot
again. If the address needs authorizing, the authorize server is asked and the
client is left to send connect again, which it does every 3 seconds
=================
*/
static int SV_ChallengeFromCookie( netadr_t from, int value )
{
	challenge_t *challenge;
	int i, oldest = 0, oldestTime = 0x7fffffff;

	// no slot until the authorize server is known: the key must be checked
	if ( SV_NeedsAuthorize( from ) && !SV_ResolveAuthorizeServer() )
	{
		return MAX_CHALLENGES;
	}

	for ( i = 0, challenge = svs.challenges; i < MAX_CHALLENGES; i++, challenge++ )
	{
		if ( challenge->time < oldestTime )
		{
			oldestTime = challenge->time;
			oldest = i;
		}
	}

	challenge = &svs.challenges[oldest];
	memset( challenge, 0, sizeof( *challenge ) );
	challenge->challenge = value;
	challenge->adr = from;
	challenge->firstTime = svs.time;
	challenge->time = svs.time;
	challenge->pingTime = svs.time;
	challenge->pingUnknown = true;
	Libcod_SetAuthorizationState( oldest, "" );

	if ( SV_NeedsAuthorize( from ) )
	{
		challenge->authorizePending = true;
		SV_AuthorizeRequest( from, value );
	}

	return oldest;
}
#endif

/*
=================
SV_GetChallenge
A "getchallenge" OOB command has been received
Returns a challenge number that can be used
in a subsequent connectResponse command.
We do this to prevent denial of service attacks that
flood the server with invalid connection IPs.  With a
challenge, they must give a valid IP address.
If we are authorizing, a challenge request will cause a packet
to be sent to the authorize server.
When an authorizeip is returned, a challenge response will be
sent to that ip.
=================
*/
void SV_GetChallenge( netadr_t from )
{
	int i;
	int oldest;
	int oldestTime;
	challenge_t *challenge;

#if LIBCOD_COMPILE_RATELIMITER == 1
	static leakyBucket_t bucket;
	static leakyBucket_t retryBucket;
	// Prevent using getchallenge as an amplifier
	if ( SVC_RateLimitAddress( from, 10, 1000 ) )
	{
		if ( !Libcod_SpamCallback( "CHALLENGE:ADDRESS", from ) )
			Com_DPrintf( "SV_GetChallenge: rate limit from %s exceeded, dropping request\n", NET_AdrToString( from ) );
		return;
	}

	// New: without the authorize server, or with sv_challengeStateless, the
	// reply is the signed challenge alone: no slot is taken, so no global
	// limit is needed, and the connect, which proves the address, takes the
	// slot and asks the authorize server (the client sends it again after 3 s)
	if ( !SV_NeedsAuthorize( from ) || sv_challengeStateless->current.boolean )
	{
		NET_OutOfBandPrint( NS_SERVER, from, va( "challengeResponse %i", SV_ChallengeCookie( from ) ) );
		return;
	}

	// Not the 10 a second getinfo and getstatus share: a flood of those
	// must not keep players out, and this reply is a few bytes. Each one that
	// passes can take a slot of the table, which must outlast a join, so the
	// limit stays; those asking again have 20 a second of their own, or a
	// flood of made-up addresses would keep every player out
	bool retry = SV_ChallengeIsRetry( from );

	if ( SVC_RateLimit( &bucket, 100, 10 ) && ( !retry || SVC_RateLimit( &retryBucket, 20, 50 ) ) )
	{
		Com_DPrintf( "SV_GetChallenge: rate limit exceeded, dropping request\n" );
		return;
	}
#endif

	oldest = 0;
	oldestTime = 0x7fffffff;

	// see if we already have a challenge for this ip
	challenge = &svs.challenges[0];
	for ( i = 0 ; i < MAX_CHALLENGES ; i++, challenge++ )
	{
		if ( !challenge->connected && NET_CompareAdr( from, challenge->adr ) )
		{
			break;
		}
		if ( challenge->time < oldestTime )
		{
			oldestTime = challenge->time;
			oldest = i;
		}
	}

	if ( i == MAX_CHALLENGES )
	{
		// this is the first time this client has asked for a challenge
		challenge = &svs.challenges[oldest];

#ifdef LIBCOD
		challenge->challenge = SV_ChallengeCookie( from );
#else
		challenge->challenge = ( ( (unsigned int)rand() << 16 ) ^ rand() ) ^ svs.time;
#endif
		challenge->adr = from;
		challenge->firstTime = svs.time;
		challenge->firstPing = 0;
		challenge->time = svs.time;
		challenge->connected = qfalse;
		i = oldest;
#ifdef LIBCOD
		Libcod_SetAuthorizationState(i, "");
#endif
	}

	// if they are on a lan address, send the challengeResponse immediately
#ifdef LIBCOD
	// sv_noAuthorize skips the authorize server for everyone (zero GUIDs)
	if ( sv_noAuthorize->current.boolean || ( !net_lanauthorize->current.boolean && Sys_IsLANAddress(from) ) )
#else
	if ( !net_lanauthorize->current.boolean && Sys_IsLANAddress(from) )
#endif
	{
		challenge->pingTime = svs.time;
		NET_OutOfBandPrint(NS_SERVER, from, va("challengeResponse %i", challenge->challenge));
		return;
	}

	if ( !SV_ResolveAuthorizeServer() )
	{
		return;
	}

	// if they have been challenging for a long time and we
	// haven't heard anything from the authoirze server, go ahead and
	// let them in, assuming the id server is down
#ifdef LIBCOD
	if ( svs.time - challenge->firstTime > sv_authorizeTimeout->current.integer )
#else
	if ( svs.time - challenge->firstTime > AUTHORIZE_TIMEOUT )
#endif
	{
		netadr_t adr = *SV_MasterAddress();

		if (!NET_CompareAdr(from, adr))
		{
			Com_DPrintf( "authorize server timed out\n" );

			challenge->pingTime = svs.time;
			NET_OutOfBandPrint( NS_SERVER, challenge->adr, va("challengeResponse %i", challenge->challenge) );

			return;
		}
	}

	// otherwise send their ip to the authorize server
	SV_AuthorizeRequest(from, svs.challenges[i].challenge);
}

/*
==================
SV_ClientEnterWorld
==================
*/
void SV_ClientEnterWorld( client_t *client, usercmd_t *cmd )
{
	gentity_t *ent;
	int clientNum;

	Com_DPrintf("Going from CS_PRIMED to CS_ACTIVE for %s\n", client->name);
	client->state = CS_ACTIVE;

	// set up the entity for the client
	clientNum = client - svs.clients;
	assert(clientNum >= 0 && clientNum < MAX_CLIENTS);
	ent = SV_GentityNum(clientNum);
	ent->s.number = clientNum;
	client->gentity = ent;

	client->deltaMessage = -1;
	client->nextSnapshotTime = svs.time;    // generate a snapshot immediately
	client->lastUsercmd = *cmd;

	// call the game begin function
	ClientBegin(client - svs.clients);
}

/*
==================
SV_FreeClient
==================
*/
void SV_FreeClient( client_t *cl )
{
	assert(cl->state > CS_ZOMBIE);
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	// Kill any existing download
	SV_CloseDownload(cl);

	if ( SV_Loaded() )
	{
		ClientDisconnect(cl - svs.clients);
	}

	SV_SetUserinfo(cl - svs.clients, NULL);
	SV_FreeClientScriptId(cl);

#ifdef LIBCOD
	Libcod_ResetClient(cl - svs.clients);
	PlusId_ClientDropped(cl - svs.clients);
#endif
}

/*
=====================
SV_DropClient

Called when the player is totally leaving the server, either willingly
or unwillingly.  This is NOT called if the entire server is quiting
or crashing -- SV_FinalCommand() will handle that
=====================
*/
void SV_DropClient( client_t *drop, const char *reason )
{
	challenge_t *challenge;
	int i;
	char name[MAX_NAME_LENGTH];

	assert(drop->state != CS_FREE);

	if ( drop->state == CS_ZOMBIE )
	{
		return;     // already dropped
	}

	assert(drop->state >= CS_ZOMBIE);

	// VoroN: Stock CoD2 bug fix: game attempts to use already freed name
	I_strncpyz(name, drop->name, sizeof(name));

	drop->dropReason = NULL;
	SV_FreeClient(drop);
	Com_DPrintf("Going to CS_ZOMBIE for %s\n", name);
	drop->state = CS_ZOMBIE;

	if ( !drop->gentity )
	{
		// see if we already have a challenge for this ip
		challenge = svs.challenges;

		for ( i = 0; i < MAX_CHALLENGES; ++i )
		{
			if ( NET_CompareAdr(drop->netchan.remoteAddress, challenge->adr) )
			{
				challenge->connected = qfalse;
				break;
			}

			challenge++;
		}
	}

	// tell everyone why they got dropped
	if ( I_stricmp(reason, "EXE_DISCONNECTED")
	        && ( sv_kickMessages->current.boolean || I_stricmp(reason, "EXE_PLAYERKICKED") )
	        && ( sv_timeoutMessages->current.boolean || I_stricmp(reason, "EXE_TIMEDOUT") )
#ifdef LIBCOD
	        && ( sv_botKickMessages->current.boolean || !drop->bIsTestClient || I_stricmp(reason, "EXE_PLAYERKICKED") )
#endif
	   )
	{
		// VoroN: another stock bug fix for broken disconnect msg due to absence of localizedstrings
		if ( !I_strnicmp(reason, "EXE", 3) || !I_strnicmp(reason, "GAME", 4) || !I_strnicmp(reason, "PC", 2) )
			SV_SendServerCommand(NULL, SV_CMD_CAN_IGNORE, "%c \"\x15%s^7 %s%s\"", 101, name, "\x14", reason);
		else
			SV_SendServerCommand(NULL, SV_CMD_CAN_IGNORE, "%c \"\x15%s^7 %s\"", 101, name, reason);
	}

	assert(drop - svs.clients >= 0 && drop - svs.clients < MAX_CLIENTS);
	Com_Printf("%i:%s %s\n", drop - svs.clients, name, reason);

	// add the disconnect command
	SV_SendServerCommand(NULL, SV_CMD_RELIABLE, "%c %d", 74, drop - svs.clients);
	SV_SendServerCommand(drop, SV_CMD_RELIABLE, "%c \"%s\"", 119, reason);

	// if this was the last client on the server, send a heartbeat
	// to the master so it is known the server is empty
	// send a heartbeat now so the master will get up to date info
	// if there is already a slot for this ip, reuse it
	for ( i = 0 ; i < sv_maxclients->current.integer ; i++ )
	{
		if ( svs.clients[i].state >= CS_CONNECTED )
		{
			break;
		}
	}

	if ( i == sv_maxclients->current.integer )
	{
		SV_Heartbeat_f();
	}
}

/*
==================
SV_DirectConnect
A "connect" OOB command has been received
==================
*/
#define PLUS_NOTICE "This server needs the current CoD2 1.3 Plus client: github.com/OpenGamePlus/OpenCoD2-Plus/releases"

/*
==================
SV_ConnectBanMessage

The text to refuse a client with, or NULL if it isn't banned
==================
*/
static const char *SV_ConnectBanMessage( netadr_t adr, int guid )
{
#ifdef LIBCOD
	if ( SV_IsBannedIp(adr) )
	{
		Com_Printf("rejected connection from permanently banned IP %s\n", NET_AdrToStringNoPort(adr));
		return "\x15You are permanently banned from this server";
	}
#endif

	if ( SV_IsBannedGuid(guid) )
	{
		Com_Printf("rejected connection from permanently banned GUID %i\n", guid);
		return "\x15You are permanently banned from this server";
	}

	if ( SV_IsTempBannedGuid(guid) )
	{
		Com_Printf("rejected connection from temporarily banned GUID %i\n", guid);
		return "\x15You are temporarily banned from this server";
	}

	return NULL;
}

#if LIBCOD_COMPILE_RATELIMITER == 1
static leakyBucket_t gamestateBuckets[MAX_CLIENTS];
static bool gamestatePending[MAX_CLIENTS];
static leakyBucket_t menuBuckets[MAX_CLIENTS];
#endif

/*
==================
SV_ReportBadPacket

New: a client's malformed packets printed a line each, so one client could
flood the console and the log. Past 10 a second they are dropped unreported
==================
*/
bool SV_ReportBadPacket()
{
#if LIBCOD_COMPILE_RATELIMITER == 1
	static leakyBucket_t bucket;

	return !SVC_RateLimit( &bucket, 10, 100 );
#else
	return true;
#endif
}

void SV_DirectConnect( netadr_t from )
{
	char userinfo[MAX_INFO_STRING];
	int i;
	client_t    *cl, *newcl;
	MAC_STATIC client_t temp;
	gentity_t *ent;
	int clientNum;
	int version;
	int qport;
	int challenge;
	const char *password;
	int startIndex;
	const char *denied;
	int count;
	int guid;
	int ping;
#ifdef LIBCOD
	int authorizationChallenge = -1;
	char plusId[22] = "";
	int plusIdFlags = 0;
#endif

	Com_DPrintf("SV_DirectConnect()\n");

#if LIBCOD_COMPILE_RATELIMITER == 1
	// Every attempt clears a client_t and can run the game's ClientConnect.
	// Bots come here too, and every player of a local proxy is 127.0.0.1,
	// which can't be spoofed; LAN addresses have no reason to send more
	if ( from.type == NA_IP && !( from.ip[0] == 127 && from.ip[1] == 0 && from.ip[2] == 0 && from.ip[3] == 1 ) && SVC_RateLimitAddress( from, 10, 1000, true ) )
	{
		if ( !Libcod_SpamCallback( "CONNECT:ADDRESS", from ) )
			Com_DPrintf( "SV_DirectConnect: rate limit from %s exceeded, dropping request\n", NET_AdrToString( from ) );
		return;
	}
#endif

	Q_strncpyz( userinfo, Cmd_Argv( 1 ), sizeof( userinfo ) );


	// DHM - Nerve :: Update Server allows any protocol to connect
	// NOTE TTimo: but we might need to store the protocol around for potential non http/ftp clients
	version = atoi( Info_ValueForKey( userinfo, "protocol" ) );

#if PROTOCOL_VERSION == 115 and defined LIBCOD
	if ( version < 115 || version > 119)
#else
	if ( version != PROTOCOL_VERSION )
#endif
	{
		NET_OutOfBandPrint( NS_SERVER, from, va("error\nEXE_SERVER_IS_DIFFERENT_VER\x15%s\n", PRODUCT_VERSION) );
		Com_DPrintf( "    rejected connect from protocol version %i (should be %i)\n", version, PROTOCOL_VERSION );
		return;
	}

	challenge = atoi( Info_ValueForKey( userinfo, "challenge" ) );
	qport = atoi( Info_ValueForKey( userinfo, "qport" ) );

	// quick reject, but not of a test client: the first one's address is all
	// zeros, as in a slot never used, so it was "too soon" for the first seconds
	for ( i = 0,cl = svs.clients ; from.type != NA_BOT && i < sv_maxclients->current.integer ; i++,cl++ )
	{
		if ( NET_CompareBaseAdr( from, cl->netchan.remoteAddress )
		        && ( cl->netchan.qport == qport
		             || from.port == cl->netchan.remoteAddress.port ) )
		{
			if ( ( svs.time - cl->lastConnectTime )
			        < ( sv_reconnectlimit->current.integer * 1000 ) )
			{
				Com_DPrintf( "%s:reconnect rejected : too soon\n", NET_AdrToString( from ) );
				return;
			}
			break;
		}
	}

	guid = 0;
	ping = 0;

	// see if the challenge is valid (local clients don't need to challenge)
	if ( !NET_IsLocalAddress( from ) )
	{
		for ( i = 0 ; i < MAX_CHALLENGES ; i++ )
		{
			if ( NET_CompareAdr( from, svs.challenges[i].adr ) )
			{
				if ( challenge == svs.challenges[i].challenge )
				{
					guid = svs.challenges[i].guid;
#ifdef LIBCOD
					authorizationChallenge = i;
#endif
					break;
				}
			}
		}
#ifdef LIBCOD
		if ( i == MAX_CHALLENGES && SV_ChallengeCookieValid( from, challenge ) )
		{
			i = SV_ChallengeFromCookie( from, challenge );

			// the authorize server can't be resolved: no reply, as SV_GetChallenge
			if ( i == MAX_CHALLENGES )
			{
				return;
			}

			authorizationChallenge = i;
		}
#endif
		if ( i == MAX_CHALLENGES )
		{
			NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_BAD_CHALLENGE" );
			return;
		}

#ifdef LIBCOD
		// no reply until the authorize server answers, or doesn't in time,
		// as SV_GetChallenge does before it sends the challenge
		if ( svs.challenges[i].authorizePending )
		{
			if ( svs.time - svs.challenges[i].firstTime <= sv_authorizeTimeout->current.integer )
			{
				return;
			}

			svs.challenges[i].authorizePending = false;
		}

		guid = svs.challenges[i].guid;
#endif

		// the authorize reply isn't always there to check this: a kicked
		// client can resend its old challenge, and LAN addresses and
		// sv_noAuthorize never get one
		const char *banMessage = SV_ConnectBanMessage( from, guid );

		if ( banMessage )
		{
			NET_OutOfBandPrint( NS_SERVER, from, va( "error\n%s", banMessage ) );
			// clear the challenge record so it won't timeout and let them through
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}

#ifdef COD2_PLUS
		// after the challenge, so that a spoofed address gets no reply
		if ( atoi( Info_ValueForKey( userinfo, "plus" ) ) != PLUS_VERSION )
		{
			const char *notice = sv_plusNotice->current.string;

			NET_OutOfBandPrint( NS_SERVER, from, va( "error\n\x15%s", *notice ? notice : PLUS_NOTICE ) );
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}
#endif

#ifdef LIBCOD
		// after the challenge, so that a spoofed address costs no ECDSA check;
		// takes pk, ps and pa out of the userinfo
		const char *refuse = PlusId_CheckConnect( from, userinfo, challenge, guid, plusId, &plusIdFlags );

		if ( refuse )
		{
			NET_OutOfBandPrint( NS_SERVER, from, va( "error\n\x15%s", refuse ) );
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}
#endif


		if ( svs.challenges[i].firstPing == 0 )
		{
			ping = svs.time - svs.challenges[i].pingTime;
			svs.challenges[i].firstPing = ping;
		}
		else
		{
			ping = svs.challenges[i].firstPing;
		}

		Com_Printf( "Client %i connecting with %i challenge ping from %s\n", i, ping, NET_AdrToString(from) );
		svs.challenges[i].connected = qtrue;

		// never reject a LAN client based on ping
#ifdef LIBCOD
		if ( !Sys_IsLANAddress( from ) && !svs.challenges[i].pingUnknown )
#else
		if ( !Sys_IsLANAddress( from ) )
#endif
		{
			if ( sv_minPing->current.integer && ping < sv_minPing->current.integer )
			{
				NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_ERR_HIGH_PING_ONLY" );
				Com_DPrintf( "Client %i rejected on a too low ping\n", i );
				return;
			}

			if ( sv_maxPing->current.integer && ping > sv_maxPing->current.integer )
			{
				NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_ERR_LOW_PING_ONLY" );
				Com_DPrintf( "Client %i rejected on a too high ping: %i\n", i, ping );
				return;
			}
		}
	}

	newcl = &temp;
	memset( newcl, 0, sizeof( client_t ) );

	// if there is already a slot for this ip, reuse it
	for ( i = 0,cl = svs.clients ; i < sv_maxclients->current.integer ; i++,cl++ )
	{
		if ( cl->state == CS_FREE )
		{
			continue;
		}
		if ( NET_CompareBaseAdr( from, cl->netchan.remoteAddress )
		        && ( cl->netchan.qport == qport
		             || from.port == cl->netchan.remoteAddress.port ) )
		{
			Com_Printf( "%s:reconnect\n", NET_AdrToString( from ) );

			if ( cl->state > CS_ZOMBIE )
				SV_FreeClient(cl);

			newcl = cl;
			memset(cl, 0, sizeof(client_t));

			goto gotnewcl;
		}
	}

	// find a client slot
	// if "sv_privateClients" is set > 0, then that number
	// of client slots will be reserved for connections that
	// have "password" set to the value of "sv_privatePassword"
	// Info requests will report the maxclients as if the private
	// slots didn't exist, to prevent people from trying to connect
	// to a full server.
	// This is to allow us to reserve a couple slots here on our
	// servers so we can play without having to kick people.

	// check for privateClient password
	password = Info_ValueForKey( userinfo, "password" );
	if ( !I_strcmpConstantTime( password, sv_privatePassword->current.string ) )
	{
		startIndex = 0;
	}
	else
	{
		// skip past the reserved slots
		startIndex = sv_privateClients->current.integer;
	}

	newcl = NULL;
	for ( i = startIndex; i < sv_maxclients->current.integer ; i++ )
	{
		cl = &svs.clients[i];
		if ( cl->state == CS_FREE )
		{
			newcl = cl;
			break;
		}
	}

	if ( !newcl )
	{
		NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_SERVERISFULL" );
		Com_DPrintf( "Rejected a connection.\n" );
		return;
	}

	// we got a newcl, so reset the reliableSequence and reliableAcknowledge
	cl->reliableAcknowledge = 0;
	cl->reliableSequence = 0;

	memset( newcl, 0, sizeof( client_t ) );

gotnewcl:
	// build a new connection
	// accept the new client
	// this is the only place a client_t is ever initialized
	*newcl = temp;
	clientNum = newcl - svs.clients;
	ent = SV_GentityNum( clientNum );
	newcl->gentity = ent;
	assert(ent->s.clientNum == ent->s.number);
	assert(!newcl->scriptId);
	newcl->scriptId = Scr_AllocArray();

	// save the challenge
	newcl->challenge = challenge;
	newcl->guid = guid;

	// save the address
	Netchan_Setup(NS_SERVER, &newcl->netchan, from, qport);
#ifdef LIBCOD
	newcl->netchan.protocol = version;
	extern int client_challenge_ping[MAX_CLIENTS];
	client_challenge_ping[clientNum] = ping;
#endif
	// init the netchan queue
	newcl->voicePacketCount = 0;
	newcl->sendVoice = 1;

	// save the userinfo
	Q_strncpyz( newcl->userinfo, userinfo, sizeof( newcl->userinfo ) );

#ifdef LIBCOD
	Libcod_ConnectAuthorizationState(clientNum, authorizationChallenge);
	// before ClientConnect, whose script callback can ask for it
	PlusId_ClientConnected(clientNum, plusId, plusIdFlags);
#endif

	// get the game a chance to reject this connection or modify the userinfo
	denied = ClientConnect(clientNum, newcl->scriptId);

	if ( denied )
	{
		// we can't just use VM_ArgPtr, because that is only valid inside a VM_Call
		NET_OutOfBandPrint(NS_SERVER, from, va("error\n%s", denied));
		Com_DPrintf("Game rejected a connection: %s.\n", denied);
		SV_FreeClientScriptId(newcl);
#ifdef LIBCOD
		PlusId_ClientDropped(clientNum);
#endif
		return;
	}

	Com_Printf("Going from CS_FREE to CS_CONNECTED for %s (num %i guid %i)\n", newcl->name, clientNum, newcl->guid);

	newcl->state = CS_CONNECTED;
	newcl->nextSnapshotTime = svs.time;
	newcl->lastPacketTime = svs.time;
	newcl->lastConnectTime = svs.time;
#if LIBCOD_COMPILE_RATELIMITER == 1
	memset( &gamestateBuckets[clientNum], 0, sizeof( gamestateBuckets[clientNum] ) );
	gamestatePending[clientNum] = false;
	memset( &menuBuckets[clientNum], 0, sizeof( menuBuckets[clientNum] ) );
#endif

	SV_UserinfoChanged( newcl );

	// send the connect packet to the client
#ifdef COD2_PLUS
	newcl->plusVersion = atoi( Info_ValueForKey( userinfo, "plus" ) );
	if ( newcl->plusVersion == PLUS_VERSION )
		NET_OutOfBandPrint( NS_SERVER, from, va( "connectResponse %i", PLUS_VERSION ) );
	else // bots and local clients, which skip the check above
#endif
	NET_OutOfBandPrint( NS_SERVER, from, "connectResponse" );

	// when we receive the first packet from the client, we will
	// notice that it is from a different serverid and that the
	// gamestate message was not just sent, forcing a retransmit
	newcl->gamestateMessageNum = -1;

	// if this was the first client on the server, or the last client
	// the server can hold, send a heartbeat to the master.
	count = 0;
	for ( i = 0,cl = svs.clients ; i < sv_maxclients->current.integer ; i++,cl++ )
	{
		if ( svs.clients[i].state >= CS_CONNECTED )
		{
			count++;
		}
	}
	if ( count == 1 || count == sv_maxclients->current.integer )
	{
		SV_Heartbeat_f();
	}
}

/*
==================
SV_FreeClients
==================
*/
void SV_FreeClients()
{
	int i;
	client_t *cl;

	for ( i = 0, cl = svs.clients; i < sv_maxclients->current.integer; i++, cl++ )
	{
		if ( cl->state < CS_CONNECTED )
			continue;

		SV_FreeClient(cl);
	}

	Z_Free(svs.clients);
}

/*
====================
SV_AuthorizeIpPacket

A packet has been returned from the authorize server.
If we have a challenge adr for that ip, send the
challengeResponse to it
====================
*/
void SV_AuthorizeIpPacket( netadr_t from )
{
	int challenge;
	int i;
	const char    *s;
	const char    *r;
	char ret[1024];

	if ( !NET_CompareBaseAdr( from, svs.authorizeAddress ) )
	{
		Com_Printf( "SV_AuthorizeIpPacket: not from authorize server\n" );
		return;
	}

	challenge = atoi( SV_Cmd_Argv( 1 ) );

	// New: cleared slots have challenge 0
	if ( !challenge )
	{
		return;
	}

	for ( i = 0 ; i < MAX_CHALLENGES ; i++ )
	{
		if ( svs.challenges[i].challenge == challenge )
		{
			break;
		}
	}

	if ( i == MAX_CHALLENGES )
	{
		Com_Printf( "SV_AuthorizeIpPacket: challenge not found\n" );
		return;
	}

	// send a packet back to the original client
	svs.challenges[i].pingTime = svs.time;

	s = SV_Cmd_Argv( 2 );
	r = SV_Cmd_Argv( 3 );

#ifdef LIBCOD
	// for getAuthorizationStatus, before sv_cracked changes it
	Libcod_SetAuthorizationState(i, r);
#endif

#ifdef LIBCOD
	if (sv_cracked->current.boolean)
	{
		s = "accept";
		r = "KEY_IS_GOOD";
	}
#endif

	if ( !Q_stricmp( s, "demo" ) )
	{
		if ( Dvar_GetBool( "fs_restrict" ) )
		{
			// a demo client connecting to a demo server
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
			                    va("challengeResponse %i", svs.challenges[i].challenge) );
			return;
		}
		// they are a demo client trying to connect to a real server
		NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr, "error\nEXE_ERR_NOT_A_DEMO_SERVER" );
		// clear the challenge record so it won't timeout and let them through
		memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
		return;
	}

	if ( !Q_stricmp( s, "accept" ) )
	{
		int guid = atoi(SV_Cmd_Argv( 4 ));
		const char *banMessage = SV_ConnectBanMessage( svs.challenges[i].adr, guid );

		if ( banMessage )
		{
			// they are a demo client trying to connect to a real server
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr, va( "error\n%s", banMessage ) );
			// clear the challenge record so it won't timeout and let them through
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}

		if ( !svs.challenges[i].connected )
		{
			// New: only before the client connects. A reply can come from
			// any address, and a reconnect with the same challenge takes
			// this GUID
			svs.challenges[i].guid = guid;
			svs.challenges[i].authorizePending = false;
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
			                    va("challengeResponse %i", svs.challenges[i].challenge) );
			return;
		}

		return;
	}

	// authorization denied
	if ( Q_stricmp( s, "deny" ) )
	{
		if ( !r || !r[0] )
		{
			NET_OutOfBandPrint(NS_SERVER, svs.challenges[i].adr, "error\nEXE_ERR_BAD_CDKEY");
		}
		else
		{
			snprintf(ret, sizeof(ret), "error\n%s", r);
			NET_OutOfBandPrint(NS_SERVER, svs.challenges[i].adr, ret);
		}

		memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
		return;
	}

	// authorization failed
	if ( !r || !r[0] )
	{
		NET_OutOfBandPrint(NS_SERVER, svs.challenges[i].adr, "error\nEXE_ERR_CDKEY_IN_USE");
		memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
		return;
	}
	else
	{
		if ( !Q_stricmp(r, "CLIENT_UNKNOWN_TO_AUTH") || !Q_stricmp(r, "BAD_CDKEY") )
		{
			NET_OutOfBandPrint(NS_SERVER, svs.challenges[i].adr, "needcdkey");
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}

		if ( !Q_stricmp(r, "INVALID_CDKEY") || !Q_stricmp(r, "BANNED_CDKEY") )
		{
			NET_OutOfBandPrint(NS_SERVER, svs.challenges[i].adr, "error\nEXE_ERR_BAD_CDKEY");
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}
	}
}

/*
=================
SV_WWWRedirectClient
=================
*/
void SV_WWWRedirectClient( client_t *cl, msg_t *msg )
{
	int downloadSize;
	fileHandle_t handle;
	int download_flag = 0;

	downloadSize = FS_SV_FOpenFileRead(cl->downloadName, &handle);

	// that should NOT happen - even regular download would fail then anyway
	if ( !downloadSize )
	{
		Com_Printf("ERROR: Client '%s': couldn't extract file size for %s\n", cl->name, cl->downloadName);
		return;
	}

	FS_FCloseFile(handle); // don't keep open, we only care about the size

#if defined(COD2_PLUS) && !defined(_WIN32)
	if ( SV_WwwPlus_IsAuto() )
	{
		// the client turns plus: into the address it plays on; the server behind a
		// router does not know it. Only a Plus client may be sent it, and only for
		// a file that the grant lets this server serve
		if ( cl->plusVersion != PLUS_VERSION || !SV_WwwPlus_Grant(cl->netchan.remoteAddress, cl->downloadName, downloadSize) )
		{
			cl->wwwFallback = qtrue; // the UDP download, as after wwwdl fail
			return;
		}
		I_strncpyz(cl->downloadURL, va("plus:%s", cl->downloadName), sizeof(cl->downloadURL));
	}
	else
#elif defined(COD2_PLUS)
	if ( !I_stricmp(sv_wwwBaseURL->current.string, "auto") )
	{
		// no HTTP worker on Windows: auto redirects nobody, the UDP download follows
		cl->wwwFallback = qtrue;
		return;
	}
#endif
	I_strncpyz(cl->downloadURL, va("%s/%s", sv_wwwBaseURL->current.string, cl->downloadName), sizeof(cl->downloadURL));
	Com_Printf("Redirecting client '%s' to %s\n", cl->name, cl->downloadURL);

	// once cl->downloadName is set (and possibly we have our listening socket), let the client know
	cl->downloadingWWW = qtrue;
	MSG_WriteByte( msg, svc_download );
	MSG_WriteShort( msg, -1 ); // block -1 means ftp/http download
	// compatible with legacy svc_download protocol: [size] [size bytes]
	// download URL, size of the download file, download flags
	MSG_WriteString( msg, cl->downloadURL );
	MSG_WriteLong( msg, downloadSize );
	if ( sv_wwwDlDisconnected->current.boolean )
	{
		download_flag = 1;
	}
	MSG_WriteLong( msg, download_flag ); // flags
	*cl->downloadName = 0;
}

/*
==================
SV_WriteDownloadToClient
Check to see if the client wants a file, open it if needed and start pumping the client
Fill up msg with data
==================
*/
void SV_WriteDownloadToClient( client_t *cl, msg_t *msg )
{
	int curindex;
	int rate;
	int blockspersnap;
	char downloadBase[MAX_QPATH];
	char *ext;
	char errorMessage[MAX_STRING_CHARS];

	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	if ( cl->state == CS_ACTIVE )
	{
		return; // Client already in game
	}
	if ( !*cl->downloadName )
	{
		return; // Nothing being downloaded
	}
	if ( cl->clientDownloadingWWW )
	{
		return; // The client acked and is downloading with ftp/http
	}
	// An open file passed these checks already, they are not redone for
	// every block
	if ( !cl->download )
	{
		// CVE-2006-2082
		// validate the download against the list of iwd files
		if ( !FS_VerifyIwd( cl->downloadName ) )
		{
			// will drop the client and leave it hanging on the other side. good for him
			SV_DropClient( cl, "illegal download request" );
			return;
		}

		// The stock iwds are never sent, and neither are the _svr_ ones, which hold
		// what only the server should have. FS_iwIwd takes the name without the
		// extension; with it, it never matched and every stock iwd could be fetched.
		// Checked before the www redirect so it applies there too.
		I_strncpyz(downloadBase, cl->downloadName, sizeof(downloadBase));
		ext = strrchr(downloadBase, '.');
		if ( ext && !I_stricmp(ext, ".iwd") )
		{
			*ext = 0;
		}
		I_strlwr(downloadBase);

		if ( FS_iwIwd(downloadBase, BASEGAME) || strstr(downloadBase, "_svr_") )
		{
			Com_Printf("clientDownload: %d : \"%s\" cannot download iwd files\n", cl - svs.clients, cl->downloadName);
			Com_sprintf(errorMessage, sizeof(errorMessage), "EXE_CANTAUTODLGAMEIWD\x15%s", cl->downloadName);
			MSG_WriteByte( msg, svc_download );
			MSG_WriteShort( msg, 0 ); // client is expecting block zero
			MSG_WriteLong( msg, -1 ); // illegal file size
			MSG_WriteString( msg, errorMessage );
			*cl->downloadName = 0;
			return;
		}
	}

#ifdef LIBCOD
	if (*sv_downloadMessage->current.string)
	{
		Com_sprintf(errorMessage, sizeof(errorMessage), "%s", sv_downloadMessage->current.string);
		MSG_WriteByte( msg, svc_download );
		MSG_WriteShort( msg, 0 ); // client is expecting block zero
		MSG_WriteLong( msg, -1 ); // illegal file size
		MSG_WriteString( msg, errorMessage );
		*cl->downloadName = 0;
		return;
	}
#endif

	// www download redirect protocol
	// NOTE: this is called repeatedly while a client connects. Maybe we should sort of cache the message or something
	// FIXME: we need to abstract this to an independant module for maximum configuration/usability by server admins
	// FIXME: I could rework that, it's crappy
	if (sv_wwwDownload->current.boolean && cl->wwwOk)
	{
		if (!cl->wwwFallback)
		{
			SV_WWWRedirectClient(cl, msg);
#ifdef COD2_PLUS
			if (!cl->wwwFallback) // no grant or not a Plus client: the UDP download below
#endif
			return;
		}
	}

	if (!cl->download)
	{
		// We open the file here

		Com_Printf( "clientDownload: %d : begining \"%s\"\n", cl - svs.clients, cl->downloadName );

		if ( !sv_allowDownload->current.boolean ||
		        ( cl->downloadSize = FS_SV_FOpenFileRead( cl->downloadName, &cl->download ) ) <= 0 )
		{
			// cannot auto-download file
			if ( !sv_allowDownload->current.boolean )
			{
				Com_Printf("clientDownload: %d : \"%s\" download disabled", cl - svs.clients, cl->downloadName);
				if (sv_pure->current.boolean)
				{
					Com_sprintf(errorMessage, sizeof(errorMessage), "EXE_AUTODL_SERVERDISABLED_PURE\x15%s", cl->downloadName);
				}
				else
				{
					Com_sprintf(errorMessage, sizeof(errorMessage), "EXE_AUTODL_SERVERDISABLED\x15%s", cl->downloadName);
				}
			}
			else
			{
				// NOTE TTimo this is NOT supposed to happen unless bug in our filesystem scheme?
				//   if the iwd is referenced, it must have been found somewhere in the filesystem
				Com_Printf("clientDownload: %d : \"%s\" file not found on server\n", cl - svs.clients, cl->downloadName);
				Com_sprintf(errorMessage, sizeof(errorMessage), "EXE_AUTODL_FILENOTONSERVER\x15%s", cl->downloadName);
			}
			MSG_WriteByte( msg, svc_download );
			MSG_WriteShort( msg, 0 ); // client is expecting block zero
			MSG_WriteLong( msg, -1 ); // illegal file size
			MSG_WriteString( msg, errorMessage );

			*cl->downloadName = 0;
			return;
		}

		// Init
		cl->downloadCurrentBlock = cl->downloadClientBlock = cl->downloadXmitBlock = 0;
		cl->downloadCount = 0;
		cl->downloadEOF = qfalse;
	}

	// Perform any reads that we need to
	while (cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW &&
	        cl->downloadSize != cl->downloadCount)
	{

		curindex = (cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW);

		if (!cl->downloadBlocks[curindex])
			cl->downloadBlocks[curindex] = (unsigned char *)Z_Malloc( MAX_DOWNLOAD_BLKSIZE );

		cl->downloadBlockSize[curindex] = FS_Read( cl->downloadBlocks[curindex], MAX_DOWNLOAD_BLKSIZE, cl->download );

		if (cl->downloadBlockSize[curindex] < 0)
		{
			// EOF right now
			cl->downloadCount = cl->downloadSize;
			break;
		}

		cl->downloadCount += cl->downloadBlockSize[curindex];

		// Load in next block
		cl->downloadCurrentBlock++;
	}

	// Check to see if we have eof condition and add the EOF block
	if (cl->downloadCount == cl->downloadSize &&
	        !cl->downloadEOF &&
	        cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW)
	{

		cl->downloadBlockSize[cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW] = 0;
		cl->downloadCurrentBlock++;

		cl->downloadEOF = qtrue;  // We have added the EOF block
	}

	// Loop up to window size times based on how many blocks we can fit in the
	// client snapMsec and rate

	// based on the rate, how many bytes can we fit in the snapMsec time of the client
	// normal rate / snapshotMsec calculation
	rate = cl->rate;

	if ( sv_maxRate->current.integer )
	{
		if ( sv_maxRate->current.integer < 1000 )
		{
			Dvar_SetInt( sv_maxRate, 1000 );
		}
		if ( sv_maxRate->current.integer < rate )
		{
			rate = sv_maxRate->current.integer;
		}
	}

	if (!rate)
	{
		blockspersnap = 1;
	}
	else
	{
		blockspersnap = ( (rate * cl->snapshotMsec) / 1000 + MAX_DOWNLOAD_BLKSIZE ) / MAX_DOWNLOAD_BLKSIZE;
	}

	if (blockspersnap < 0)
		blockspersnap = 1;

	if (blockspersnap > 7) // 2048 block size * 8 == 16384 is a max msg len, tldr can't send more than 7 blocks.
		blockspersnap = 7; // fixes crash when client set snaps value too low

#ifdef LIBCOD
	blockspersnap = 1; // always one block for fast dl
#endif

	while (blockspersnap--)
	{
		// Write out the next section of the file, if we have already reached our window,
		// automatically start retransmitting

		if (cl->downloadClientBlock == cl->downloadCurrentBlock)
			return; // Nothing to transmit

		if (cl->downloadXmitBlock == cl->downloadCurrentBlock)
		{
			// We have transmitted the complete window, should we start resending?

			//FIXME:  This uses a hardcoded one second timeout for lost blocks
			//the timeout should be based on client rate somehow
			if (svs.time - cl->downloadSendTime > 1000)
				cl->downloadXmitBlock = cl->downloadClientBlock;
			else
				return;
		}

		// Send current block
		curindex = (cl->downloadXmitBlock % MAX_DOWNLOAD_WINDOW);

		MSG_WriteByte( msg, svc_download );
		MSG_WriteShort( msg, cl->downloadXmitBlock );

		// block zero is special, contains file size
		if ( cl->downloadXmitBlock == 0 )
			MSG_WriteLong( msg, cl->downloadSize );

		MSG_WriteShort( msg, cl->downloadBlockSize[curindex] );

		// Write the block
		if ( cl->downloadBlockSize[curindex] )
		{
			MSG_WriteData( msg, cl->downloadBlocks[curindex], cl->downloadBlockSize[curindex] );
		}

		Com_DPrintf( "clientDownload: %d : writing block %d\n", cl - svs.clients, cl->downloadXmitBlock );

		// Move on to the next block
		// It will get sent with next snap shot.  The rate will keep us in line.
		cl->downloadXmitBlock++;
		cl->downloadSendTime = svs.time;
	}
}

/*
==================
SV_CloseDownload
clear/free any download vars
==================
*/
void SV_CloseDownload( client_t *cl )
{
	int i;

	// EOF
	if (cl->download)
	{
		FS_FCloseFile( cl->download );
	}

	cl->download = 0;
	*cl->downloadName = 0;

	// Free the temporary buffer space
	for (i = 0; i < MAX_DOWNLOAD_WINDOW; i++)
	{
		if (cl->downloadBlocks[i])
		{
			Z_Free( cl->downloadBlocks[i] );
			cl->downloadBlocks[i] = NULL;
		}
	}
}

/*
==================
SV_ClientThink

Also called by bot code
==================
*/
void SV_ClientThink( client_t *cl, usercmd_t *cmd )
{
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);
#ifdef LIBCOD
	int oldButtons = cl->lastUsercmd.buttons;
#endif
	cl->lastUsercmd = *cmd;

	if ( cl->state != CS_ACTIVE )
	{
		return;     // may have been kicked during the last usercmd
	}

	G_SetLastServerTime(cl - svs.clients, cmd->serverTime);
	ClientThink(cl - svs.clients);

#ifdef LIBCOD
	extern void Scr_ClientThinkCallbacks(client_t *cl, int oldButtons);
	Scr_ClientThinkCallbacks(cl, oldButtons);
#endif
}

/*
==================
SV_UserMove
The message usually contains all the movement commands
that were in the last three packets, so that the information
in dropped packets can be recovered.
On very fast clients, there may be multiple usercmd packed into
each of the backup packets.
==================
*/
void SV_UserMove( client_t *cl, msg_t *msg, qboolean delta )
{
	int i, key;
	int cmdCount;
	usercmd_t nullcmd;
	usercmd_t cmds[MAX_PACKET_USERCMDS];
	usercmd_t   *cmd, *oldcmd;
	playerState_t *ps;

	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	if ( delta )
	{
		cl->deltaMessage = cl->messageAcknowledge;
	}
	else
	{
		cl->deltaMessage = -1;
	}

	if ( cl->reliableSequence - cl->reliableAcknowledge > MAX_RELIABLE_COMMANDS - 1 )
	{
		return;
	}

	cmdCount = MSG_ReadByte( msg );

	if ( cmdCount < 1 )
	{
		if ( SV_ReportBadPacket() )
			Com_Printf( "cmdCount < 1\n" );
		return;
	}

	if ( cmdCount > MAX_PACKET_USERCMDS )
	{
		if ( SV_ReportBadPacket() )
			Com_Printf( "cmdCount > MAX_PACKET_USERCMDS\n" );
		return;
	}

	// use the checksum feed in the key
	key = sv.checksumFeed;
	// also use the message acknowledge
	key ^= cl->messageAcknowledge;
	// also use the last acknowledged server command in the key
	key ^= Com_HashKey( cl->reliableCommandInfo[ cl->reliableAcknowledge & ( MAX_RELIABLE_COMMANDS - 1 ) ].cmd, 32 );
	ps = SV_GameClientNum(cl - svs.clients);
	assert(ps);
	assert(BG_ValidateWeaponNumber( ps->weapon ));
	MSG_SetDefaultUserCmd(ps, &nullcmd);
	oldcmd = &nullcmd;

	for ( i = 0 ; i < cmdCount ; i++ )
	{
		cmd = &cmds[i];
		MSG_ReadDeltaUsercmdKey( msg, key, oldcmd, cmd );
		if ( !BG_IsWeaponValid(ps, cmd->weapon) )
			cmd->weapon = ps->weapon;
		assert(ps->offHandIndex == static_cast<byte>( ps->offHandIndex ));
		if ( !BG_IsWeaponValid(ps, cmd->offHandIndex) )
			cmd->offHandIndex = ps->offHandIndex;
		oldcmd = cmd;
	}

	// save time for ping calculation
	cl->frames[ cl->messageAcknowledge & PACKET_MASK ].messageAcked = svs.time;

	// if this is the first usercmd we have received
	// this gamestate, put the client into the world
	if ( cl->state == CS_PRIMED )
	{
		SV_ClientEnterWorld( cl, cmds );
		// the moves can be processed normaly
	}

	// a bad cp command was sent, drop the client
	if ( sv_pure->current.boolean != 0 && cl->pureAuthentic == 0 )
	{
		SV_DropClient( cl, "EXE_CANNOTVALIDATEPURECLIENT" );
		return;
	}

	if ( cl->state != CS_ACTIVE )
	{
		cl->deltaMessage = -1;
		return;
	}

	// usually, the first couple commands will be duplicates
	// of ones we have previously received, but the servertimes
	// in the commands will cause them to be immediately discarded
	for ( i =  0 ; i < cmdCount ; i++ )
	{
		// if this is a cmd from before a map_restart ignore it
		if ( cmds[i].serverTime > cmds[cmdCount-1].serverTime )
		{
			continue;
		}
		// extremely lagged or cmd from before a map_restart
		//if ( cmds[i].serverTime > svs.time + 3000 ) {
		//	continue;
		//}
		// don't execute if this is an old cmd which is already executed
		// these old cmds are included when cl_packetdup > 0
		if ( cmds[i].serverTime <= cl->lastUsercmd.serverTime )
		{
			continue;
		}
#if LIBCOD_COMPILE_PLAYER == 1
		SV_ClientThink_libcod(cl, &cmds[ i ]);
#else
		SV_ClientThink(cl, &cmds[ i ]);
#endif
	}
}

/*
==================
SV_BotUserMove
==================
*/
void SV_BotUserMove( client_t *cl )
{
	usercmd_t ucmd;

	if ( cl->gentity == NULL )
	{
		return;
	}

	memset(&ucmd, 0, sizeof(ucmd));

	ucmd.weapon = SV_GameClientNum(cl - svs.clients)->weapon;

	if ( !G_GetClientArchiveTime(cl - svs.clients) )
	{
		if ( randomf() < 0.5 )
			ucmd.buttons |= BUTTON_ATTACK;

		if ( randomf() < 0.5 )
			ucmd.buttons |= (BUTTON_USE | BUTTON_USERELOAD);

		if ( randomf() < 0.33f )
		{
			ucmd.forwardmove = BUTTON_FORWARD;
		}
		else
		{
			if ( randomf() < 0.5 )
				ucmd.forwardmove = BUTTON_BACK;
		}

		if ( randomf() < 0.33f )
		{
			ucmd.rightmove = BUTTON_FORWARD;
		}
		else
		{
			if ( randomf() < 0.5 )
				ucmd.rightmove = BUTTON_BACK;
		}

		if ( randomf() < 0.33f )
			ucmd.angles[0] = (int)(crandom() * 360.0);

		if ( randomf() < 0.33f )
			ucmd.angles[1] = (int)(crandom() * 360.0);

		if ( randomf() < 0.33f )
			ucmd.angles[2] = (int)(crandom() * 360.0);
	}

	cl->deltaMessage = cl->netchan.outgoingSequence - 1;
#if LIBCOD_COMPILE_PLAYER == 1
	SV_ClientThink_libcod(cl, &ucmd);
#else
	SV_ClientThink(cl, &ucmd);
#endif
}

/*
===================
SV_AddTestClient
===================
*/
int botport = 0;
gentity_t *SV_AddTestClient()
{
	netadr_t adr;
	usercmd_t nullcmd;
	client_t *client;
	char userinfo[MAX_INFO_STRING];

	int num = 0;

	for ( client = svs.clients; num < sv_maxclients->current.integer && client->state; client++ )
	{
		num++;
	}

	if ( num == sv_maxclients->current.integer )
	{
		return NULL;
	}

	char name[MAX_NAME_LENGTH];
	Com_sprintf(name, sizeof(name), "bot%d", botport);
#ifdef LIBCOD
	// a name set with setNextTestClientName
	if ( testClientName[0] )
		I_strncpyz(name, testClientName, sizeof(name));
#endif

	snprintf(
	    userinfo,
	    sizeof(userinfo),
	    "connect \"\\cg_predictItems\\1\\cl_anonymous\\0\\color\\4\\head\\default\\model\\multi\\snaps\\20\\rate\\5000\\name\\"
	    "%s\\password\\%s\\protocol\\%d\"",
	    name,
	    g_password->current.string,
	    PROTOCOL_VERSION);

	SV_Cmd_TokenizeString(userinfo);
	memset(&adr, 0, sizeof(adr));

	adr.type = NA_BOT;
	adr.port = botport++;

	SV_DirectConnect(adr);
	num = 0;

	for ( client = svs.clients; num < sv_maxclients->current.integer && (client->state == CS_FREE || !NET_CompareBaseAdr(adr, client->netchan.remoteAddress)); client++ )
	{
		num++;
	}

	if ( num == sv_maxclients->current.integer )
	{
		return NULL;
	}

	client->bIsTestClient = qtrue;
	SV_SendClientGameState(client);
	memset(&nullcmd, 0, sizeof(nullcmd));
	SV_ClientEnterWorld(client, &nullcmd);

	return SV_GentityNum(num);
}

/*
================
SV_SendClientGameState
Sends the first message from the server to a connected client.
This will be sent on the initial connection and upon each new map load.
It will be resent if the client acknowledges a later message but has
the wrong gamestate.
================
*/
#if LIBCOD_COMPILE_PLAYER == 1
int gamestate_size[MAX_CLIENTS] = {0};
#endif
void SV_SendClientGameState( client_t *client )
{
	int start;
	entityState_t   *base, nullstate;
	msg_t msg;
	byte msgBuffer[MAX_MSGLEN];

	assert(client - svs.clients >= 0 && client - svs.clients < MAX_CLIENTS);

	while ( client->state && client->netchan.unsentFragments )
	{
		SV_Netchan_TransmitNextFragment(&client->netchan);
	}

	Com_DPrintf( "SV_SendClientGameState() for %s\n", client->name );
	Com_DPrintf( "Going from CS_CONNECTED to CS_PRIMED for %s\n", client->name );
	client->state = CS_PRIMED;
	client->pureAuthentic = 0;
	client->downloadingWWW = qfalse; // the redirect is over: SV_ExecuteClientMessage checks the serverId again

	// when we receive the first packet from the client, we will
	// notice that it is from a different serverid and that the
	// gamestate message was not just sent, forcing a retransmit
	client->gamestateMessageNum = client->netchan.outgoingSequence;

	MSG_Init( &msg, msgBuffer, sizeof( msgBuffer ) );

	// NOTE, MRE: all server->client messages now acknowledge
	// let the client know which reliable clientCommands we have received
	MSG_WriteLong( &msg, client->lastClientCommand );

	// send any server commands waiting to be sent first.
	// we have to do this cause we send the client->reliableSequence
	// with a gamestate and it sets the clc.serverCommandSequence at
	// the client side
	SV_UpdateServerCommandsToClient( client, &msg );

	// send the gamestate
	MSG_WriteByte( &msg, svc_gamestate );
	MSG_WriteLong( &msg, client->reliableSequence );

	// write the configstrings
	for ( start = 0 ; start < MAX_CONFIGSTRINGS ; start++ )
	{
		if ( sv.configstrings[start][0] )
		{
			MSG_WriteByte( &msg, svc_configstring );
			MSG_WriteShort( &msg, start );
#if PROTOCOL_VERSION == 115 and defined LIBCOD
			MSG_WriteBigString( &msg, SV_ModifyConfigstringIwdChkSum( client, start ) );
#else
			MSG_WriteBigString( &msg, sv.configstrings[start] );
#endif
		}
	}

	// write the baselines
	memset( &nullstate, 0, sizeof( nullstate ) );

	for ( start = 0 ; start < MAX_GENTITIES; start++ )
	{
		base = &sv.svEntities[start].baseline.s;
		if ( !base->number )
		{
			continue;
		}
		MSG_WriteByte( &msg, svc_baseline );
		MSG_WriteDeltaEntity( &msg, &nullstate, base, qtrue );
	}

	MSG_WriteByte( &msg, svc_EOF );
	MSG_WriteLong( &msg, client - svs.clients );

	// write the checksum feed
	MSG_WriteLong( &msg, sv.checksumFeed );
	MSG_WriteByte( &msg, svc_EOF );

	// NERVE - SMF - debug info
	Com_DPrintf( "Sending %i bytes in gamestate to client: %i\n", msg.cursize, client - svs.clients );
#if LIBCOD_COMPILE_PLAYER == 1
	gamestate_size[client - svs.clients] = msg.cursize;
#endif
	// deliver this to the client
	SV_SendMessageToClient( &msg, client );
}

/*
==================
SV_SendRequestedGameState

A gamestate a client asked for. Each one is the whole map state compressed and
sent at once, so the requests a client can make are limited. A refused one is
sent from a later packet of the client: donedl and wwwdl are not asked again,
and the client would wait for it until it times out.
==================
*/
static bool SV_SendRequestedGameState( client_t *cl )
{
#if LIBCOD_COMPILE_RATELIMITER == 1
	if ( SVC_RateLimit( &gamestateBuckets[cl - svs.clients], 5, 1000 ) )
	{
		Com_DPrintf( "SV_SendRequestedGameState: rate limit from %s exceeded\n", cl->name );
		gamestatePending[cl - svs.clients] = true;
		return false;
	}

	gamestatePending[cl - svs.clients] = false;
#endif

	SV_SendClientGameState( cl );
	return true;
}

/*
=================
SV_AuthorizeRequest
=================
*/
void SV_AuthorizeRequest( netadr_t from, int challenge )
{
	char gameDir[MAX_STRING_CHARS];
	dvar_t *fs_game;

	if ( svs.authorizeAddress.type == NA_BAD )
		return;

	gameDir[0] = '\0';
	fs_game = Dvar_RegisterString("fs_game", "", DVAR_SERVERINFO | DVAR_SYSTEMINFO | DVAR_INIT | DVAR_CHANGEABLE_RESET);

	if ( fs_game )
	{
		if ( fs_game->current.string[0] )
			I_strncpyz(gameDir, fs_game->current.string, sizeof(gameDir));
	}

	Com_DPrintf("sending getIpAuthorize for %s\n", NET_AdrToString(from));
	NET_OutOfBandPrint(NS_SERVER, svs.authorizeAddress, va("getIpAuthorize %i %i.%i.%i.%i %s %i", challenge, from.ip[0], from.ip[1], from.ip[2], from.ip[3], gameDir, Dvar_GetBool("sv_allowAnonymous")));
}

/*
=================
SV_VerifyIwds_f

If we are pure, disconnect the client if they do no meet the following conditions:

1. the first two checksums match our view of cgame and ui DLLs
   Wolf specific: the checksum is the checksum of the iwd we found the DLL in
2. there are no any additional checksums that we do not have

This routine would be a bit simpler with a goto but i abstained

=================
*/
static void SV_VerifyIwds_f( client_t *cl )
{
	int nChkSum1, nChkSum2, nClientPaks, nServerPaks, i, j, nCurArg;
	int nClientChkSum[1024];
	int nServerChkSum[1024];
	const char *pPaks, *pArg;
	qboolean bGood = qtrue;

#if PROTOCOL_VERSION == 115 and defined LIBCOD
	if ( cl->netchan.protocol == 119 )
	{
		cl->pureAuthentic = 1;
		return;
	}
#endif

	bGood = qtrue;
	nChkSum1 = nChkSum2 = 0;
	nClientPaks = Cmd_Argc();

	// start at arg 2 ( skip serverId cl_paks )
	nCurArg = 1;

	// we basically use this while loop to avoid using 'goto' :)
	while ( bGood )
	{
		// must be at least 2: "cl_paks cgame ui @ firstref ... numChecksums"
		// numChecksums is encoded
		if ( nClientPaks < 2 )
		{
			bGood = qfalse;
			break;
		}
		// should be sitting at the delimeter now
		pArg = Cmd_Argv( nCurArg++ );
		if ( *pArg != '@' )
		{
			bGood = qfalse;
			break;
		}
		// store checksums since tokenization is not re-entrant
		for ( i = 0; nCurArg < nClientPaks; i++ )
		{
			nClientChkSum[i] = atoi( Cmd_Argv( nCurArg++ ) );
		}

		// store number to compare against (minus one cause the last is the number of checksums)
		nClientPaks = i - 1;
		if ( nClientPaks < 0 )
		{
			bGood = qfalse;
			break;
		}

		// get the pure checksums of the pk3 files loaded by the server
		pPaks = FS_LoadedIwdPureChecksums();
		Cmd_TokenizeString( pPaks );
		nServerPaks = Cmd_Argc();
		if ( nServerPaks > 1024 )
		{
			nServerPaks = 1024;
		}

		for ( i = 0; i < nServerPaks; i++ )
		{
			nServerChkSum[i] = atoi( Cmd_Argv( i ) );
		}

		// New: the check below costs the square of the client's count, and
		// distinct checksums all loaded by the server are at most as many
		if ( nClientPaks > nServerPaks )
		{
			bGood = qfalse;
			break;
		}

		// make sure none of the client check sums are the same
		// so the client can't send 5 the same checksums
		for ( i = 0; i < nClientPaks; i++ )
		{
			for ( j = 0; j < nClientPaks; j++ )
			{
				if ( i == j )
				{
					continue;
				}
				if ( nClientChkSum[i] == nClientChkSum[j] )
				{
					bGood = qfalse;
					break;
				}
			}
			if ( bGood == qfalse )
			{
				break;
			}
		}
		if ( bGood == qfalse )
		{
			break;
		}

		// check if the client has provided any pure checksums of pk3 files not loaded by the server
		for ( i = 0; i < nClientPaks; i++ )
		{
			for ( j = 0; j < nServerPaks; j++ )
			{
				if ( nClientChkSum[i] == nServerChkSum[j] )
				{
					break;
				}
			}
			if ( j >= nServerPaks )
			{
				bGood = qfalse;
				break;
			}
		}
		if ( bGood == qfalse )
		{
			break;
		}

		// check if the number of checksums was correct
		nChkSum1 = sv.checksumFeed;
		for ( i = 0; i < nClientPaks; i++ )
		{
			nChkSum1 ^= nClientChkSum[i];
		}
		nChkSum1 ^= nClientPaks;
		if ( nChkSum1 != nClientChkSum[nClientPaks] )
		{
			bGood = qfalse;
			break;
		}

		// break out
		break;
	}

	if ( bGood )
	{
		cl->pureAuthentic = 1;
	}
	else
	{
		cl->pureAuthentic = 2;
	}
}

/*
=================
SV_ResetPureClient_f
=================
*/
static void SV_ResetPureClient_f( client_t *cl )
{
	cl->pureAuthentic = 0;
}

/*
==================
SV_MutePlayer_f
==================
*/
static void SV_MutePlayer_f( client_t *cl )
{
	int muteClient = atoi(SV_Cmd_Argv(1));

	if ( muteClient < 0 || muteClient >= MAX_CLIENTS )
	{
		if ( SV_ReportBadPacket() )
			Com_Printf("Invalid mute client %i\n", muteClient);
		return;
	}

	cl->muteList[muteClient] = true;
}

/*
==================
SV_UnmutePlayer_f
==================
*/
static void SV_UnmutePlayer_f( client_t *cl )
{
	int muteClient = atoi(SV_Cmd_Argv(1));

	if ( muteClient < 0 || muteClient >= MAX_CLIENTS )
	{
		if ( SV_ReportBadPacket() )
			Com_Printf("Invalid unmute client %i\n", muteClient);
		return;
	}

	cl->muteList[muteClient] = false;
}

/*
==================
SV_UpdateUserinfo_f
==================
*/
static void SV_UpdateUserinfo_f( client_t *cl )
{
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);
	I_strncpyz(cl->userinfo, SV_Cmd_Argv(1), sizeof( cl->userinfo ));
	SV_UserinfoChanged(cl);
	// call prog code to allow overrides
#ifdef LIBCOD
	hook_ClientUserinfoChanged(cl - svs.clients);
#else
	ClientUserinfoChanged(cl - svs.clients);
#endif
}

/*
=================
SV_Disconnect_f

The client is going to disconnect, so remove the connection immediately  FIXME: move to game?
=================
*/
static void SV_Disconnect_f( client_t *cl )
{
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);
	SV_DropClient(cl, "EXE_DISCONNECTED");
}

/*
==================
SV_BeginDownload_f
==================
*/
static void SV_BeginDownload_f( client_t *cl )
{
	// Kill any existing download
	SV_CloseDownload(cl);

	// cl->downloadName is non-zero now, SV_WriteDownloadToClient will see this and open
	// the file itself
	I_strncpyz(cl->downloadName, SV_Cmd_Argv(1), sizeof( cl->downloadName ));
}

/*
==================
SV_NextDownload_f

The argument will be the last acknowledged block from the client, it should be
the same as cl->downloadClientBlock
==================
*/
static void SV_NextDownload_f( client_t *cl )
{
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);
	int block = atoi( Cmd_Argv( 1 ) );

	// New: and only of a block already read. Acks of blocks never sent moved
	// the window past the file read so far, and the next frame read all the
	// blocks in between at once
	if ( block == cl->downloadClientBlock && block < cl->downloadCurrentBlock )
	{
		Com_DPrintf( "clientDownload: %d : client acknowledge of block %d\n", cl - svs.clients, block );

		// Find out if we are done.  A zero-length block indicates EOF
		if ( cl->downloadBlockSize[cl->downloadClientBlock % MAX_DOWNLOAD_WINDOW] == 0 )
		{
			Com_Printf( "clientDownload: %d : file \"%s\" completed\n", cl - svs.clients, cl->downloadName );
			SV_CloseDownload( cl );
			return;
		}

		cl->downloadSendTime = svs.time;
		cl->downloadClientBlock++;
		return;
	}
	// We aren't getting an acknowledge for the correct block, drop the client
	// FIXME: this is bad... the client will never parse the disconnect message
	//			because the cgame isn't loaded yet
	SV_DropClient( cl, "broken download" );
}

/*
==================
SV_StopDownload_f

Abort a download if in progress
==================
*/
static void SV_StopDownload_f( client_t *cl )
{
	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	if ( *cl->downloadName )
	{
		Com_DPrintf( "clientDownload: %d : file \"%s\" aborted\n", cl - svs.clients, cl->downloadName );
	}

	SV_CloseDownload( cl );
}

/*
==================
SV_DoneDownload_f

Downloads are finished
==================
*/
static void SV_DoneDownload_f( client_t *cl )
{
	// a client in the game has nothing to download, and each reply is a full gamestate
	if ( cl->state == CS_ACTIVE )
		return;

	Com_DPrintf( "clientDownload: %s Done\n", cl->name );
	// resend the game state to update any clients that entered during the download
	SV_SendRequestedGameState( cl );
}

/*
==================
SV_RetransmitDownload_f

The argument will be the last acknowledged block from the client, it should be
the same as cl->downloadClientBlock
==================
*/
static void SV_RetransmitDownload_f( client_t *cl )
{
	if ( atoi(SV_Cmd_Argv(1)) == cl->downloadClientBlock )
		cl->downloadXmitBlock = cl->downloadClientBlock;
}

/*
==================
SV_WWWDownload_f
==================
*/
static void SV_WWWDownload_f( client_t *cl )
{
	const char *subcmd;

	subcmd = SV_Cmd_Argv(1);

	// only accept wwwdl commands for clients which we first flagged as wwwdl ourselves;
	// chkfail comes after the gamestate that ends the redirect
	if ( !cl->downloadingWWW && Q_stricmp( subcmd, "chkfail" ) )
	{
		Com_Printf("SV_WWWDownload: unexpected wwwdl '%s' for client '%s'\n", subcmd, cl->name);
		SV_DropClient(cl, "PC_PATCH_1_1_UNEXPECTEDDOWLOADMESSAGE");
		return;
	}

	// New: a client in the game could send chkfail and be sent a gamestate,
	// running ClientBegin again (as donedl did)
	if ( cl->state == CS_ACTIVE )
		return;

	if ( !Q_stricmp( subcmd, "ack" ) )
	{
		if ( cl->clientDownloadingWWW )
			Com_Printf("WARNING: dupe wwwdl ack from client '%s'\n", cl->name);

		cl->clientDownloadingWWW = 1;
		return;
	}

	if ( !Q_stricmp( subcmd, "bbl8r" ) )
	{
		SV_DropClient(cl, "PC_PATCH_1_1_DOWNLOADDISCONNECTED");
		return;
	}

	// below for messages that only happen during/after download
#ifdef COD2_PLUS
	// a client that refuses the redirect URL sends fail without an ack (the Plus 123
	// client refuses plus:); fall back to the UDP download rather than drop it
	if ( !cl->clientDownloadingWWW && Q_stricmp( subcmd, "fail" ) && Q_stricmp( subcmd, "chkfail" ) )
#else
	if ( !cl->clientDownloadingWWW )
#endif
	{
		Com_Printf("SV_WWWDownload: unexpected wwwdl '%s' for client '%s'\n", subcmd, cl->name);
		SV_DropClient(cl, "PC_PATCH_1_1_UNEXPECTEDDOWLOADMESSAGE");
		return;
	}

	if ( !Q_stricmp( subcmd, "done" ) )
	{
		SV_CloseDownload(cl);
		cl->clientDownloadingWWW = 0;
		return;
	}

	if ( !Q_stricmp( subcmd, "fail" ) )
	{
		Com_Printf( "Client '%s' reported that the http download of '%s' failed, falling back to a server download\n", cl->name, cl->downloadName);
		SV_CloseDownload(cl);
		cl->clientDownloadingWWW = 0;
		cl->wwwFallback = 1;
		SV_SendRequestedGameState(cl);
		return;
	}

	if ( !Q_stricmp( subcmd, "chkfail" ) )
	{
		Com_Printf( "WARNING: client '%s' reports that the redirect download for '%s' had wrong checksum.\n", cl->name, cl->downloadName);
		Com_Printf("         you should check your download redirect configuration.\n");
		SV_CloseDownload(cl);
		cl->clientDownloadingWWW = 0;
		cl->wwwFallback = 1;
		SV_SendRequestedGameState(cl);
		return;
	}

	Com_Printf("SV_WWWDownload: unknown wwwdl subcommand '%s' for client '%s'\n", subcmd, cl->name);
	SV_DropClient(cl, "PC_PATCH_1_1_UNEXPECTEDDOWLOADMESSAGE");
}

typedef struct
{
	const char *name;
	void ( *func )( client_t *cl );
} ucmd_t;

static ucmd_t ucmds[] =
{
	{"userinfo",     SV_UpdateUserinfo_f,     },
	{"disconnect",   SV_Disconnect_f,         },
	{"cp",           SV_VerifyIwds_f,         },
#ifdef LIBCOD
	{"vdr",          SV_ResetPureClient_libcod,    },
#else
	{"vdr",          SV_ResetPureClient_f,    },
#endif
	{"download",     SV_BeginDownload_f,      },
	{"nextdl",       SV_NextDownload_f,       },
	{"stopdl",       SV_StopDownload_f,       },
	{"donedl",       SV_DoneDownload_f,       },
	{"retransdl",    SV_RetransmitDownload_f, },
	{"muteplayer",   SV_MutePlayer_f,         },
	{"unmuteplayer", SV_UnmutePlayer_f,       },
	{ "wwwdl",       SV_WWWDownload_f,        },
	{NULL, NULL}
};

/*
==================
SV_ExecuteClientCommand
Also called by bot code
==================
*/
void SV_ExecuteClientCommand( client_t *cl, const char *s, qboolean clientOK )
{
	ucmd_t  *u;

	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	Cmd_TokenizeString( s );

	// see if it is a server level command
	for ( u = ucmds ; u->name ; u++ )
	{
		if ( !strcmp( Cmd_Argv( 0 ), u->name ) )
		{
			u->func( cl );
			break;
		}
	}

	if ( clientOK )
	{
		// pass unknown strings to the game
		if ( !u->name && SV_Loaded() )
		{
			Cmd_ReplaceControlChars();

#ifdef LIBCOD
			hook_ClientCommand( cl - svs.clients );
#else
			ClientCommand( cl - svs.clients );
#endif
		}
	}
}

/*
===============
SV_ClientCommand
===============
*/
static qboolean SV_ClientCommand( client_t *cl, msg_t *msg, int *executed )
{
	int seq;
	const char  *s;
	qboolean clientOk = qtrue;
	qboolean floodprotect = qtrue;
	char strBuf[MAX_STRING_CHARS];

	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	seq = MSG_ReadLong( msg );
	s = MSG_ReadString( msg, strBuf, sizeof(strBuf) );

	// see if we have already executed it
	if ( cl->lastClientCommand >= seq )
	{
		return qtrue;
	}

	if ( sv_showCommands->current.boolean )
		Com_DPrintf( "clientCommand: %s : %i : %s\n", cl->name, seq, s );

	// drop the connection if we have somehow lost commands
	if ( seq > cl->lastClientCommand + 1 )
	{
		Com_Printf( "Client %s lost %i clientCommands\n", cl->name, seq - cl->lastClientCommand + 1 );
		SV_DropClient( cl, "EXE_LOSTRELIABLECOMMANDS" );
		return qfalse;
	}

	// New: flood protection only keeps commands from the game, so one
	// message of hundreds of commands ran them all in one frame. The client
	// sends again every command not yet acknowledged
	if ( ++*executed > 64 )
	{
		return qfalse;
	}

	// Gordon: AHA! Need to steal this for some other stuff BOOKMARK
	// NERVE - SMF - some server game-only commands we cannot have flood protect
	// userinfo runs even when flood protected, but it used to delay the next command
	if ( !Q_strncmp( "team ", s, 5 ) || !Q_strncmp( "score ", s, 6 ) || !Q_strncmp( "mr ", s, 3 ) || !Q_strncmp( "userinfo ", s, 9 ) )
	{
//		Com_DPrintf( "Skipping flood protection for: %s\n", s );
		floodprotect = qfalse;
	}

#if LIBCOD_COMPILE_RATELIMITER == 1
	// New: mr and score skip flood protection, which would break menus, but
	// each mr notifies menuresponse and runs the gametype's scripts: a burst
	// of 20, then 20 a second, is far more than menus and the scoreboard send
	if ( cl->state >= CS_ACTIVE && ( !Q_strncmp( "mr ", s, 3 ) || !Q_strncmp( "score ", s, 6 ) )
	        && SVC_RateLimit( &menuBuckets[cl - svs.clients], 20, 50 ) )
	{
		clientOk = qfalse;
		Com_DPrintf( "client menu command ignored for %s: %s\n", cl->name, s );
	}
#endif

	// malicious users may try using too many string commands
	// to lag other players.  If we decide that we want to stall
	// the command, we will stop processing the rest of the packet,
	// including the usercmd.  This causes flooders to lag themselves
	// but not other people
	// We don't do this when the client hasn't been active yet since its
	// normal to spam a lot of commands when downloading
	if (cl->state >= CS_ACTIVE &&      // (SA) this was commented out in Wolf.  Did we do that?
	        sv_floodProtect->current.boolean &&
	        svs.time < cl->nextReliableTime &&
	        floodprotect )
	{
		// ignore any other text messages from this client but let them keep playing
		// TTimo - moved the ignored verbose to the actual processing in SV_ExecuteClientCommand, only printing if the core doesn't intercept
		clientOk = qfalse;
		Com_DPrintf("client text ignored for %s: %s\n", cl->name, SV_Cmd_Argv(0));
	}

	// don't allow another command for 800 msec
	if ( floodprotect )
	{
		cl->nextReliableTime = svs.time + 800;
	}

	SV_ExecuteClientCommand( cl, s, clientOk );

	cl->lastClientCommand = seq;
	Com_sprintf( cl->lastClientCommandString, sizeof( cl->lastClientCommandString ), "%s", s );

	return qtrue;       // continue procesing
}

// The command itself, not a chat line that happens to contain the word
static qboolean SV_IsNextDownloadCommand( const char *command )
{
	return !Q_strncmp( command, "nextdl", 6 ) && ( command[6] == ' ' || command[6] == 0 );
}

/*
===================
SV_ExecuteClientMessage
Parse a client packet
===================
*/
void SV_ExecuteClientMessage( client_t *cl, msg_t *msg )
{
	byte msgBuf[MAX_MSGLEN];
	msg_t decompressMsg;
	int c;
	int executed = 0;

	assert(cl - svs.clients >= 0 && cl - svs.clients < MAX_CLIENTS);

	MSG_Init(&decompressMsg, msgBuf, sizeof(msgBuf));
	decompressMsg.cursize = MSG_ReadBitsCompress(&msg->data[msg->readcount], msg->cursize - msg->readcount, msgBuf, sizeof(msgBuf));

	// a message that fills the buffer was cut short, so its end cannot be trusted
	if ( decompressMsg.cursize == decompressMsg.maxsize )
	{
		SV_DropClient(cl, "oversize client message");
		return;
	}

	// if this is a usercmd from a previous gamestate,
	// ignore it or retransmit the current gamestate
	//
	// if the client was downloading, let it stay at whatever serverId and
	// gamestate it was at.  This allows it to keep downloading even when
	// the gamestate changes.  After the download is finished, we'll
	// notice and send it a new game state
	//
	// show_bug.cgi?id=536
	// don't drop as long as previous command was a nextdl, after a dl is done, downloadName is set back to ""
	// but we still need to read the next message to move to next download or send gamestate
	// I don't like this hack though, it must have been working fine at some point, suspecting the fix is somewhere else
	if ( cl->serverId != sv_serverId_value && !*cl->downloadName && !SV_IsNextDownloadCommand(cl->lastClientCommandString)
	        && !cl->downloadingWWW && !cl->clientDownloadingWWW )
	{
		if ( (cl->serverId & 0xF0) == (sv_serverId_value & 0xF0) )   // TTimo - use a comparison here to catch multiple map_restart
		{
			// they just haven't caught the map_restart yet
			// Com_DPrintf( "%s : ignoring pre map_restart / outdated client message\n", cl->name );
			if ( cl->state == CS_PRIMED )
				SV_ClientEnterWorld(cl, &cl->lastUsercmd);
			return;
		}

		// if we can tell that the client has dropped the last
		// gamestate we sent them, resend it
		if ( cl->messageAcknowledge > cl->gamestateMessageNum )
		{
			Com_DPrintf( "%s : dropped gamestate, resending\n", cl->name );

			if ( SV_SendRequestedGameState( cl ) && ( net_lanauthorize->current.boolean || !Sys_IsLANAddress(cl->netchan.remoteAddress) ) )
				SV_AuthorizeRequest(cl->netchan.remoteAddress, cl->challenge);

		}

		return;
	}

#if LIBCOD_COMPILE_RATELIMITER == 1
	if ( gamestatePending[cl - svs.clients] && cl->state != CS_ACTIVE )
		SV_SendRequestedGameState( cl );
#endif

	// read optional clientCommand strings
	do
	{
		c = MSG_ReadBits(&decompressMsg, 3);
		if ( c == clc_EOF )
		{
			break;
		}
		if ( c != clc_clientCommand )
		{
			break;
		}
		if ( !SV_ClientCommand( cl, &decompressMsg, &executed ) )
		{
			return; // we couldn't execute it because of the flood protection
		}
		if ( cl->state == CS_ZOMBIE )
		{
			return; // disconnect command
		}
	}
	while ( 1 );

	if ( sv_pure->current.boolean && cl->pureAuthentic == 2 )
	{
		cl->nextSnapshotTime = -1;
		SV_DropClient(cl, "EXE_UNPURECLIENTDETECTED");
		cl->state = CS_ACTIVE;
		SV_SendClientSnapshot(cl);
		cl->state = CS_ZOMBIE;
	}

	// read the usercmd_t
	if ( c == clc_move )
	{
		SV_UserMove( cl, &decompressMsg, qtrue );
	}
	else if ( c == clc_moveNoDelta )
	{
		SV_UserMove( cl, &decompressMsg, qfalse );
	}
	else if ( c != clc_EOF )
	{
		if ( SV_ReportBadPacket() )
			Com_Printf( "WARNING: bad command byte %i for client %i\n", c, cl - svs.clients );
	}
}
