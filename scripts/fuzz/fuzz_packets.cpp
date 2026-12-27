// libFuzzer harness for everything a remote client can send. It is linked into
// a whole server (fuzz_packets.py builds and runs it): once the map runs, each
// input is a list of packets that go through SV_PacketEvent, from two players
// in the game and from strangers. A Com_Error is a finding too: no packet
// should be able to end the map.
#include "../../src/qcommon/qcommon.h"
#include "../../src/qcommon/netchan.h"
#include "../../src/server/server.h"
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <unistd.h>

extern "C" int LLVMFuzzerRunDriver( int *argc, char ***argv, int (*callback)( const uint8_t *data, size_t size ) );

void SV_PacketEvent( netadr_t from, msg_t *msg );
void SV_SendClientGameState( client_t *client );
void SV_ClientEnterWorld( client_t *client, usercmd_t *cmd );
int MSG_WriteBitsCompress( byte *from, byte *to, int fromSizeBytes, int toSizeBytes );
void MSG_WriteDeltaUsercmdKey( msg_t *msg, int key, usercmd_t *from, usercmd_t *to );
extern dvar_t *com_fixedtime;

#define PLAYERS 2
#define BASE_PORT 5000

static bool fuzzing;

// the linker sends the engine's calls here (-Wl,--wrap)
void Real_Com_Frame() asm( "__real__Z9Com_Framev" );
void Wrap_Com_Frame() asm( "__wrap__Z9Com_Framev" );
int Wrap_Sys_SendPacket( int length, const void *data, netadr_t to ) asm( "__wrap__Z14Sys_SendPacketiPKv8netadr_t" );
void Real_Com_Error( int code, const char *fmt, ... ) asm( "__real__Z9Com_Error11errorParm_tPKcz" );
void Wrap_Com_Error( int code, const char *fmt, ... ) asm( "__wrap__Z9Com_Error11errorParm_tPKcz" );

// nothing leaves this computer
int Wrap_Sys_SendPacket( int, const void *, netadr_t )
{
	return 1;
}

void Wrap_Com_Error( int code, const char *fmt, ... )
{
	va_list args;
	char text[4096];

	va_start( args, fmt );
	vsnprintf( text, sizeof( text ), fmt, args );
	va_end( args );

	if ( fuzzing )
	{
		fprintf( stderr, "FUZZ: Com_Error %d: %s\n", code, text );
		abort();
	}

	Real_Com_Error( code, "%s", text );
}

struct Input
{
	const uint8_t *data;
	size_t size;

	int next()
	{
		if ( !size )
			return 0;
		size--;
		return *data++;
	}

	int take( byte *out, int max )
	{
		int length = next();
		length |= next() << 8;
		if ( length > max )
			length = max;
		if ( (size_t)length > size )
			length = size;
		memcpy( out, data, length );
		data += length;
		size -= length;
		return length;
	}
};

static netadr_t Address( int player )
{
	netadr_t adr;

	memset( &adr, 0, sizeof( adr ) );
	adr.type = NA_IP;
	adr.ip[0] = 127;
	adr.ip[3] = 1;
	adr.port = BASE_PORT + player;
	return adr;
}

static void Deliver( netadr_t from, const void *data, int length )
{
	static byte buffer[MAX_MSGLEN];
	msg_t msg;

	MSG_Init( &msg, buffer, sizeof( buffer ) );
	memcpy( buffer, data, length );
	msg.cursize = length;
	SV_PacketEvent( from, &msg );
}

static client_t *FindClient( int player )
{
	for ( int i = 0; i < sv_maxclients->current.integer; i++ )
	{
		client_t *cl = &svs.clients[i];

		if ( cl->state > CS_ZOMBIE && cl->netchan.remoteAddress.type == NA_IP && cl->netchan.qport == BASE_PORT + player )
			return cl;
	}

	return NULL;
}

// a connect with a good challenge; extra is more userinfo
static void Connect( int player, const char *extra )
{
	char text[2048];
	netadr_t from = Address( player );
	challenge_t *challenge = &svs.challenges[player];

	memset( challenge, 0, sizeof( *challenge ) );
	challenge->adr = from;
	challenge->challenge = 1000 + player;
	challenge->firstPing = 20;
	// the reconnect limit would refuse a player that just left
	for ( int i = 0; i < sv_maxclients->current.integer; i++ )
		svs.clients[i].lastConnectTime = -100000;

	// player 1 of a 1.0 build is a 1.3 client, whose packets differ
	int length = snprintf( text, sizeof( text ), "\xff\xff\xff\xff" "connect \"\\protocol\\%d\\challenge\\%d\\qport\\%d\\name\\p%d\\rate\\25000\\snaps\\20\\cl_voice\\1\\cl_wwwDownload\\1\\plus\\123%s\"",
	                       player ? 118 : PROTOCOL_VERSION, 1000 + player, BASE_PORT + player, player, extra );
	Deliver( from, text, length < (int)sizeof( text ) ? length : sizeof( text ) - 1 );
}

// a message as the client's netchan sends it: header, acknowledges, then the
// payload, compressed and XORed unless it is raw
static void SendMessage( int player, client_t *cl, byte *payload, int length, bool raw, int skew )
{
	static byte packet[MAX_MSGLEN];
	msg_t msg;

	MSG_Init( &msg, packet, sizeof( packet ) );
	MSG_WriteLong( &msg, cl->netchan.incomingSequence + 1 );
	MSG_WriteShort( &msg, cl->netchan.qport );

	int serverId = ( sv_serverId_value & 0xff ) ^ ( skew & 1 ? 0x11 : 0 );
	int messageAck = cl->netchan.outgoingSequence - ( skew >> 1 & 7 );
	int reliableAck = cl->reliableSequence - ( skew >> 4 & 7 );

	if ( messageAck < 0 )
		messageAck = 0;
	if ( reliableAck < 0 )
		reliableAck = 0;

	MSG_WriteByte( &msg, serverId );
	MSG_WriteLong( &msg, messageAck );
	MSG_WriteLong( &msg, reliableAck );

	if ( raw )
	{
		MSG_WriteData( &msg, payload, length );
	}
	else
	{
		int size = MSG_WriteBitsCompress( payload, packet + msg.cursize, length, sizeof( packet ) - msg.cursize );

		if ( size < 0 )
			return;

		// SV_Netchan_Decode, which undoes itself
		const byte *string = (const byte *)cl->reliableCommandInfo[reliableAck & ( MAX_RELIABLE_COMMANDS - 1 )].cmd;
		byte key = cl->challenge ^ (byte)serverId ^ messageAck;

		for ( int i = 0, index = 0; i < size; i++, index++ )
		{
			if ( !string[index] )
				index = 0;
			key ^= string[index] << ( i & 1 );
			packet[msg.cursize + i] ^= key;
		}

		msg.cursize += size;
	}

	Deliver( Address( player ), packet, msg.cursize );
}

static void SendCommand( int player, client_t *cl, const char *text )
{
	static byte message[MAX_MSGLEN];
	msg_t msg;

	cl->nextReliableTime = 0; // no flood protection
	MSG_Init( &msg, message, sizeof( message ) );
	MSG_WriteBits( &msg, 2, 3 );
	MSG_WriteLong( &msg, cl->lastClientCommand + 1 );
	MSG_WriteString( &msg, text );
	MSG_WriteBits( &msg, 3, 3 );
	SendMessage( player, cl, message, msg.cursize, false, 0 );
}

// answers the team or the weapon menu, whichever starts with name
static void AnswerMenu( int player, client_t *cl, const char *name, const char *response )
{
	for ( int i = 0; i < MAX_SCRIPT_MENUS; i++ )
	{
		char menu[64];

		SV_GetConfigstring( i + CS_SCRIPT_MENUS, menu, sizeof( menu ) );

		if ( !strncmp( menu, name, strlen( name ) ) )
			SendCommand( player, cl, va( "mr %d %d %s", Dvar_GetInt( "sv_serverId" ), i, response ) );
	}
}

static client_t *Player( int player )
{
	client_t *cl = FindClient( player );

	if ( cl )
		return cl;

	Connect( player, "" );
	cl = FindClient( player );

	if ( cl )
	{
		usercmd_t cmd;

		memset( &cmd, 0, sizeof( cmd ) );
		SV_SendClientGameState( cl );
		SV_ClientEnterWorld( cl, &cmd );
		// the gametype's script waits for each answer from the next frame on
		Real_Com_Frame();
		AnswerMenu( player, cl, "team_", player ? "axis" : "allies" );
		Real_Com_Frame();
		AnswerMenu( player, cl, "weapon_", player ? "kar98k_mp" : "enfield_mp" );
		Real_Com_Frame();
	}

	return cl;
}

// 12 bytes a move, each 50 ms after the one before
static void WriteMoves( client_t *cl, msg_t *msg, const byte *data, int length )
{
	usercmd_t from, to;
	playerState_t *ps = SV_GameClientNum( cl - svs.clients );
	int count = length / 12 > 8 ? 8 : length / 12;
	int time = svs.time - 400;
	int key = sv.checksumFeed ^ cl->netchan.outgoingSequence
	          ^ Com_HashKey( cl->reliableCommandInfo[cl->reliableSequence & ( MAX_RELIABLE_COMMANDS - 1 )].cmd, 32 );

	// time to move again: the real clock is much slower than the fuzzer
	ps->commandTime = time;
	cl->lastUsercmd.serverTime = time;

	MSG_WriteBits( msg, 1, 3 );
	MSG_WriteByte( msg, count );
	MSG_SetDefaultUserCmd( ps, &from );

	for ( int i = 0; i < count; i++, data += 12 )
	{
		to = from;
		to.serverTime = time += 50;
		to.buttons = data[0] | data[1] << 8 | ( data[2] & 7 ) << 16;
		to.weapon = data[2] & 8 ? data[3] : ps->weapon;
		to.offHandIndex = data[2] & 16 ? data[4] : ps->offHandIndex;
		to.angles[0] = data[5] << 8 | data[6];
		to.angles[1] = data[7] << 8 | data[8];
		to.angles[2] = data[2] & 32 ? data[9] << 8 : 0;
		to.forwardmove = data[10] & 1 ? 127 : data[10] & 2 ? -127 : 0;
		to.rightmove = data[10] & 4 ? 127 : data[10] & 8 ? -127 : 0;
		MSG_WriteDeltaUsercmdKey( msg, key, &from, &to );
		from = to;
	}
}

// catches a Com_Error inside common.cpp, which --wrap does not see; needed again
// after each Com_Frame, which leaves its own frame there
#define CATCH_COM_ERROR() \
	if ( setjmp( *(jmp_buf *)Sys_GetValue( THREAD_VALUE_COM_ERROR ) ) ) \
	{ \
		fprintf( stderr, "FUZZ: Com_Error in common.cpp\n" ); \
		abort(); \
	}

static int FuzzOne( const uint8_t *data, size_t size )
{
	static byte buffer[4096], message[MAX_MSGLEN];
	static int count;
	Input in = { data, size };
	int frames = 0;

	while ( in.size )
	{
		int op = in.next();
		int player = op >> 7;
		client_t *cl = Player( player );

		CATCH_COM_ERROR();

		if ( !cl )
		{
			fprintf( stderr, "FUZZ: player %d cannot connect\n", player );
			abort();
		}

		// a bad acknowledge drops nobody but stops every later message
		cl->reliableAcknowledge = cl->reliableSequence;

		switch ( op & 7 )
		{
		case 0: // connectionless: from the player, or each from another address for the rate limits
		{
			static unsigned int host;
			netadr_t from = Address( player );

			if ( !( op & 0x40 ) )
			{
				from.ip[1] = ++host >> 16;
				from.ip[2] = host >> 8;
				from.ip[3] = host;
			}

			memset( buffer, 0xff, 4 );
			Deliver( from, buffer, 4 + in.take( buffer + 4, 2000 ) );
			break;
		}

		case 1: // any message, sent correctly
		{
			int skew = in.next();
			SendMessage( player, cl, buffer, in.take( buffer, sizeof( buffer ) ), false, skew );
			break;
		}

		case 2: // any bytes where the compressed ones go
		{
			int skew = in.next();
			SendMessage( player, cl, buffer, in.take( buffer, 1400 ), true, skew );
			break;
		}

		case 3: // any bytes after a good sequence and qport: fragments
		{
			int sequence = ( cl->netchan.incomingSequence + 1 ) | ( op & 0x40 ? 0 : 0x80000000 );
			short qport = cl->netchan.qport;

			memcpy( buffer, &sequence, 4 );
			memcpy( buffer + 4, &qport, 2 );
			Deliver( Address( player ), buffer, 6 + in.take( buffer + 6, 1400 ) );
			break;
		}

		case 4: // connect again with more userinfo, or the authorize server's answer
		{
			if ( op & 0x40 )
			{
				int length = snprintf( (char *)buffer, 64, "\xff\xff\xff\xff" "ipAuthorize %d ", 1000 + player );

				svs.authorizeAddress = Address( 9 );
				Deliver( Address( 9 ), buffer, length + in.take( buffer + length, 1000 ) );
				break;
			}

			char extra[1024];
			int length = in.take( (byte *)extra, sizeof( extra ) - 1 );

			extra[length] = 0;
			Connect( player, extra );
			break;
		}

		case 5: // a client command, or an answer to a menu
		{
			int length = in.take( buffer, 1200 );

			buffer[length] = 0;
			SendCommand( player, cl, op & 0x40 ? va( "mr %d %s", Dvar_GetInt( "sv_serverId" ), buffer ) : (char *)buffer );
			break;
		}

		case 6: // moves: any bytes, or well formed ones that the game runs
		{
			msg_t msg;
			int length = in.take( buffer, 1200 );

			MSG_Init( &msg, message, sizeof( message ) );

			if ( op & 0x40 )
				WriteMoves( cl, &msg, buffer, length );
			else
			{
				MSG_WriteBits( &msg, length & 1, 3 );
				MSG_WriteData( &msg, buffer, length );
			}

			SendMessage( player, cl, message, msg.cursize, false, 0 );
			break;
		}

		case 7: // the server's answer: snapshots, downloads, voice
			if ( ++frames > 4 )
				break;
			Real_Com_Frame();
			CATCH_COM_ERROR();
			break;
		}
	}

	if ( ++count % 32 == 0 )
	{
		Real_Com_Frame();
		if ( !com_sv_running->current.boolean )
		{
			fprintf( stderr, "FUZZ: the map ended\n" );
			abort();
		}
	}

	return 0;
}

void Wrap_Com_Frame()
{
	static int frames;

	Real_Com_Frame();

	if ( ++frames < 100 )
		return;

	if ( !com_sv_running->current.boolean )
	{
		fprintf( stderr, "FUZZ: no map is running\n" );
		_exit( 2 );
	}

	// libFuzzer's arguments, one per line
	static char *argv[64];
	int argc = 0;
	char *args = strdup( getenv( "FUZZ_ARGS" ) );

	argv[argc++] = (char *)"fuzz_packets";
	for ( char *arg = strtok( args, "\n" ); arg && argc < 63; arg = strtok( NULL, "\n" ) )
		argv[argc++] = arg;

	com_fixedtime->current.integer = 50; // each frame is one server frame
	char **list = argv;
	fuzzing = true;
	_exit( LLVMFuzzerRunDriver( &argc, &list, FuzzOne ) );
}
