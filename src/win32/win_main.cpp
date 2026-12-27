/*
===========================================================================
Copyright (C) 1999-2005 Id Software, Inc.

This file is part of Quake III Arena source code.

Quake III Arena source code is free software; you can redistribute it
and/or modify it under the terms of the GNU General Public License as
published by the Free Software Foundation; either version 2 of the License,
or (at your option) any later version.

Quake III Arena source code is distributed in the hope that it will be
useful, but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License
along with Foobar; if not, write to the Free Software
Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
===========================================================================
*/
// win_main.c

#include "win_local.h"
#include "resource.h"
#include <errno.h>
#include <float.h>
#include <fcntl.h>
#include <stdio.h>
#include <direct.h>
#include <io.h>
#include <conio.h>
#include <time.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/cmd.h"
#include "../qcommon/netchan.h"
#include "../universal/universal_public.h"


static char		sys_cmdline[MAX_STRING_CHARS];

/*
==================
Sys_BeginProfiling
==================
*/
void Sys_BeginProfiling( void ) {
	// this is just used on the mac build
}

/*
=============
Sys_Error

Show the early console as an error dialog
=============
*/
extern void Sys_HideInput( void );
void Sys_Error( const char *error, ... ) {
	va_list		argptr;
	char		text[4096];
    MSG        msg;

	va_start (argptr, error);
	vsnprintf (text, sizeof( text ), error, argptr);
	va_end (argptr);

	Conbuf_AppendText( text );
	Conbuf_AppendText( "\n" );

#if 0
	Sys_SetErrorText( text );
#endif

	Sys_ShowConsole( 1, qtrue );

	timeEndPeriod( 1 );

#ifndef DEDICATED
	IN_Shutdown();
#endif

	Sys_HideInput();

	// wait for the user to quit
	while ( 1 ) {
		if (!GetMessage (&msg, NULL, 0, 0))
			Com_Quit_f ();
		TranslateMessage (&msg);
      	DispatchMessage (&msg);
	}

	Sys_DestroyConsole();

	exit (1);
}

/*
==============
Sys_Quit
==============
*/
void Sys_Quit( void ) {
	timeEndPeriod( 1 );
	Dvar_Shutdown();
	Cmd_Shutdown();
	Hunk_Shutdown();
#ifndef DEDICATED
	IN_Shutdown();
#endif
	Sys_DestroyConsole();

	exit (0);
}

/*
==============
Sys_Print
==============
*/
void Sys_Print( const char *msg ) {
	Conbuf_AppendText( msg );
}


/*
==============
Sys_Mkdir
==============
*/
void Sys_Mkdir( const char *path ) {
	_mkdir (path);
}

/*
==============
Sys_Cwd
==============
*/
char *Sys_Cwd( void ) {
	static char cwd[MAX_OSPATH];

	_getcwd( cwd, sizeof( cwd ) - 1 );
	cwd[MAX_OSPATH-1] = 0;

	return cwd;
}

/*
==============
Sys_DefaultCDPath
==============
*/
const char *Sys_DefaultCDPath( void ) {
	return "";
}

/*
==============
Sys_DefaultBasePath
==============
*/
char *Sys_DefaultBasePath( void ) {
	return Sys_Cwd();
}

/*
==============================================================

DIRECTORY SCANNING

==============================================================
*/

#define	MAX_FOUND_FILES	0x1000
void Sys_ListFilteredFiles( const char *basedir, const char *subdirs, const char *filter, char **list, int *numfiles ) {
	char		search[MAX_OSPATH], newsubdirs[MAX_OSPATH];
	char		filename[MAX_OSPATH];
	int			findhandle;
	struct _finddata_t findinfo;

	if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
		return;
	}

	if (strlen(subdirs)) {
		Com_sprintf( search, sizeof(search), "%s\\%s\\*", basedir, subdirs );
	}
	else {
		Com_sprintf( search, sizeof(search), "%s\\*", basedir );
	}

	findhandle = _findfirst (search, &findinfo);
	if (findhandle == -1) {
		return;
	}

	do {
		if (findinfo.attrib & _A_SUBDIR) {
			if (Q_stricmp(findinfo.name, ".") && Q_stricmp(findinfo.name, "..")) {
				if (strlen(subdirs)) {
					Com_sprintf( newsubdirs, sizeof(newsubdirs), "%s\\%s", subdirs, findinfo.name);
				}
				else {
					Com_sprintf( newsubdirs, sizeof(newsubdirs), "%s", findinfo.name);
				}
				Sys_ListFilteredFiles( basedir, newsubdirs, filter, list, numfiles );
			}
		}
		if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
			break;
		}
		Com_sprintf( filename, sizeof(filename), "%s\\%s", subdirs, findinfo.name );
		if (!Com_FilterPath( filter, filename, qfalse ))
			continue;
		list[ *numfiles ] = CopyString( filename );
		(*numfiles)++;
	} while ( _findnext (findhandle, &findinfo) != -1 );

	_findclose (findhandle);
}

static qboolean strgtr(const char *s0, const char *s1) {
	int l0, l1, i;

	l0 = strlen(s0);
	l1 = strlen(s1);

	if (l1<l0) {
		l0 = l1;
	}

	for(i=0;i<l0;i++) {
		if (s1[i] > s0[i]) {
			return qtrue;
		}
		if (s1[i] < s0[i]) {
			return qfalse;
		}
	}
	return qfalse;
}

char **Sys_ListFiles( const char *directory, const char *extension, const char *filter, int *numfiles, qboolean wantsubs ) {
	char		search[MAX_OSPATH];
	int			nfiles;
	char		**listCopy;
	char		*list[MAX_FOUND_FILES];
	struct _finddata_t findinfo;
	int			findhandle;
	int			flag;
	int			i;

	if (filter) {

		nfiles = 0;
		Sys_ListFilteredFiles( directory, "", filter, list, &nfiles );

		list[ nfiles ] = 0;
		*numfiles = nfiles;

		if (!nfiles)
			return NULL;

		listCopy = (char **)Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
		for ( i = 0 ; i < nfiles ; i++ ) {
			listCopy[i] = list[i];
		}
		listCopy[i] = NULL;

		return listCopy;
	}

	if ( !extension) {
		extension = "";
	}

	// passing a slash as extension will find directories
	if ( extension[0] == '/' && extension[1] == 0 ) {
		extension = "";
		flag = 0;
	} else {
		flag = _A_SUBDIR;
	}

	Com_sprintf( search, sizeof(search), "%s\\*%s", directory, extension );

	// search
	nfiles = 0;

	findhandle = _findfirst (search, &findinfo);
	if (findhandle == -1) {
		*numfiles = 0;
		return NULL;
	}

	do {
		if ( (!wantsubs && flag ^ ( findinfo.attrib & _A_SUBDIR )) || (wantsubs && findinfo.attrib & _A_SUBDIR) ) {
			if ( nfiles == MAX_FOUND_FILES - 1 ) {
				break;
			}
			list[ nfiles ] = CopyString( findinfo.name );
			nfiles++;
		}
	} while ( _findnext (findhandle, &findinfo) != -1 );

	list[ nfiles ] = 0;

	_findclose (findhandle);

	// return a copy of the list
	*numfiles = nfiles;

	if ( !nfiles ) {
		return NULL;
	}

	listCopy = (char **)Z_Malloc( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	do {
		flag = 0;
		for(i=1; i<nfiles; i++) {
			if (strgtr(listCopy[i-1], listCopy[i])) {
				char *temp = listCopy[i];
				listCopy[i] = listCopy[i-1];
				listCopy[i-1] = temp;
				flag = 1;
			}
		}
	} while(flag);

	return listCopy;
}

void	Sys_FreeFileList( char **list ) {
	int		i;

	if ( !list ) {
		return;
	}

	for ( i = 0 ; list[i] ; i++ ) {
		Z_Free( list[i] );
	}

	Z_Free( list );
}

//========================================================


/*
================
Sys_GetClipboardData

================
*/
char *Sys_GetClipboardData( void ) {
	char *data = NULL;
	char *cliptext;

	if ( OpenClipboard( NULL ) != 0 ) {
		HANDLE hClipboardData;

		if ( ( hClipboardData = GetClipboardData( CF_TEXT ) ) != 0 ) {
			if ( ( cliptext = (char *)GlobalLock( hClipboardData ) ) != 0 ) {
				data = (char *)Z_Malloc( GlobalSize( hClipboardData ) + 1 );
				Q_strncpyz( data, cliptext, GlobalSize( hClipboardData ) );
				GlobalUnlock( hClipboardData );
				
				strtok( data, "\n\r\b" );
			}
		}
		CloseClipboard();
	}
	return data;
}

/*
========================================================================

BACKGROUND FILE STREAMING

========================================================================
*/

void Sys_InitStreamThread( void ) {
}

void Sys_ShutdownStreamThread( void ) {
}

void Sys_EndStreamedFile( fileHandle_t f ) {
}

void Sys_StreamSeek( fileHandle_t f, int offset, int origin ) {
   FS_Seek( f, offset, origin );
}

/*
========================================================================

EVENT LOOP

========================================================================
*/

#define	MAX_QUED_EVENTS		256
#define	MASK_QUED_EVENTS	( MAX_QUED_EVENTS - 1 )

sysEvent_t	eventQue[MAX_QUED_EVENTS];
int			eventHead, eventTail;
byte		sys_packetReceived[MAX_MSGLEN];

/*
================
Sys_QueEvent

A time of 0 will get the current time
Ptr should either be null, or point to a block of data that can
be freed by the game later.
================
*/
void Sys_QueEvent( int time, sysEventType_t type, int value, int value2, int ptrLength, void *ptr ) {
	sysEvent_t	*ev;

	ev = &eventQue[ eventHead & MASK_QUED_EVENTS ];
	if ( eventHead - eventTail >= MAX_QUED_EVENTS ) {
		Com_Printf("Sys_QueEvent: overflow\n");
		// we are discarding an event, but don't leak memory
		if ( ev->evPtr ) {
			Z_Free( ev->evPtr );
		}
		eventTail++;
	}

	eventHead++;

	if ( time == 0 ) {
		time = Sys_Milliseconds();
	}

	ev->evTime = time;
	ev->evType = type;
	ev->evValue = value;
	ev->evValue2 = value2;
	ev->evPtrLength = ptrLength;
	ev->evPtr = ptr;
}

/*
================
Sys_GetEvent

================
*/
sysEvent_t Sys_GetEvent( void ) {
    MSG			msg;
	sysEvent_t	ev;
	char		*s;
	msg_t		netmsg;
	netadr_t	adr;

	// return if we have data
	if ( eventHead > eventTail ) {
		eventTail++;
		return eventQue[ ( eventTail - 1 ) & MASK_QUED_EVENTS ];
	}

	// pump the message loop
	while (PeekMessage (&msg, NULL, 0, 0, PM_NOREMOVE)) {
		if ( !GetMessage (&msg, NULL, 0, 0) ) {
			Com_Quit_f();
		}

		// save the msg time, because wndprocs don't have access to the timestamp
		g_wv.sysMsgTime = msg.time;

		TranslateMessage (&msg);
      	DispatchMessage (&msg);
	}

	// check for console commands
	s = Sys_ConsoleInput();
	if ( s ) {
		char	*b;
		int		len;

		len = strlen( s ) + 1;
		b = (char *)Z_Malloc( len );
		Q_strncpyz( b, s, len-1 );
		Sys_QueEvent( 0, SE_CONSOLE, 0, 0, len, b );
	}

	// check for network packets
	MSG_Init( &netmsg, sys_packetReceived, sizeof( sys_packetReceived ) );
	if ( Sys_GetPacket ( &adr, &netmsg ) ) {
		netadr_t		*buf;
		int				len;

		// copy out to a seperate buffer for qeueing
		// the readcount stepahead is for SOCKS support
		len = sizeof( netadr_t ) + netmsg.cursize - netmsg.readcount;
		buf = (netadr_t *)Z_Malloc( len );
		*buf = adr;
		memcpy( buf+1, &netmsg.data[netmsg.readcount], netmsg.cursize - netmsg.readcount );
		Sys_QueEvent( 0, SE_PACKET, 0, 0, len, buf );
	}

	// return if we have data
	if ( eventHead > eventTail ) {
		eventTail++;
		return eventQue[ ( eventTail - 1 ) & MASK_QUED_EVENTS ];
	}

	// create an empty event to return

	memset( &ev, 0, sizeof( ev ) );
	ev.evTime = timeGetTime();

	return ev;
}

//================================================================

/*
=================
Sys_In_Restart_f

Restart the input subsystem
=================
*/
void Sys_In_Restart_f( void ) {
	IN_Shutdown();
	IN_Init();
}


/*
=================
Sys_Net_Restart_f

Restart the network subsystem
=================
*/
void Sys_Net_Restart_f( void ) {
	NET_Restart();
}


/*
================
Sys_Init

Called after the common systems (cvars, files, etc)
are initialized
================
*/
#define OSR2_BUILD_NUMBER 1111
#define WIN98_BUILD_NUMBER 1998

void Sys_Init( void ) {
#if 0
	int cpuid;
#endif

	// make sure the timer is high precision, otherwise
	// NT gets 18ms resolution
	timeBeginPeriod( 1 );

#ifndef DEDICATED
	Cmd_AddCommand ("in_restart", Sys_In_Restart_f);
#endif
	Cmd_AddCommand ("net_restart", Sys_Net_Restart_f);

	g_wv.osversion.dwOSVersionInfoSize = sizeof( g_wv.osversion );

	if (!GetVersionEx (&g_wv.osversion))
		Sys_Error ("Couldn't get OS info");

	if (g_wv.osversion.dwMajorVersion < 4)
		Sys_Error ("Quake3 requires Windows version 4 or greater");
	if (g_wv.osversion.dwPlatformId == VER_PLATFORM_WIN32s)
		Sys_Error ("Quake3 doesn't run on Win32s");

	if ( g_wv.osversion.dwPlatformId == VER_PLATFORM_WIN32_NT )
	{
		Dvar_RegisterString( "arch", "winnt", DVAR_ROM );
	}
	else if ( g_wv.osversion.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS )
	{
		if ( LOWORD( g_wv.osversion.dwBuildNumber ) >= WIN98_BUILD_NUMBER )
		{
			Dvar_RegisterString( "arch", "win98", DVAR_ROM );
		}
		else if ( LOWORD( g_wv.osversion.dwBuildNumber ) >= OSR2_BUILD_NUMBER )
		{
			Dvar_RegisterString( "arch", "win95 osr2.x", DVAR_ROM );
		}
		else
		{
			Dvar_RegisterString( "arch", "win95", DVAR_ROM );
		}
	}
	else
	{
		Dvar_RegisterString( "arch", "unknown Windows variant", DVAR_ROM );
	}
#if 0
	//
	// figure out our CPU
	//
	Dvar_RegisterString( "sys_cpustring", "detect", DVAR_NOFLAG );
	if ( !Q_stricmp( Dvar_GetString( "sys_cpustring"), "detect" ) )
	{
		Com_Printf( "...detecting CPU, found " );

		cpuid = Sys_GetProcessorId();

		switch ( cpuid )
		{
		case CPUID_GENERIC:
			Dvar_RegisterString( "sys_cpustring", "generic", DVAR_ROM );
			break;
		case CPUID_INTEL_UNSUPPORTED:
			Dvar_RegisterString( "sys_cpustring", "x86 (pre-Pentium)", DVAR_ROM );
			break;
		case CPUID_INTEL_PENTIUM:
			Dvar_RegisterString( "sys_cpustring", "x86 (P5/PPro, non-MMX)", DVAR_ROM );
			break;
		case CPUID_INTEL_MMX:
			Dvar_RegisterString( "sys_cpustring", "x86 (P5/Pentium2, MMX)", DVAR_ROM );
			break;
		case CPUID_INTEL_KATMAI:
			Dvar_RegisterString( "sys_cpustring", "Intel Pentium III", DVAR_ROM );
			break;
		case CPUID_AMD_3DNOW:
			Dvar_RegisterString( "sys_cpustring", "AMD w/ 3DNow!", DVAR_ROM );
			break;
		case CPUID_AXP:
			Dvar_RegisterString( "sys_cpustring", "Alpha AXP", DVAR_ROM );
			break;
		default:
			Com_Error( ERR_FATAL, "Unknown cpu type %d\n", cpuid );
			break;
		}
	}
	else
	{
		Com_Printf( "...forcing CPU type to " );
		if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "generic" ) )
		{
			cpuid = CPUID_GENERIC;
		}
		else if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "x87" ) )
		{
			cpuid = CPUID_INTEL_PENTIUM;
		}
		else if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "mmx" ) )
		{
			cpuid = CPUID_INTEL_MMX;
		}
		else if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "3dnow" ) )
		{
			cpuid = CPUID_AMD_3DNOW;
		}
		else if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "PentiumIII" ) )
		{
			cpuid = CPUID_INTEL_KATMAI;
		}
		else if ( !Q_stricmp( Dvar_GetString( "sys_cpustring" ), "axp" ) )
		{
			cpuid = CPUID_AXP;
		}
		else
		{
			Com_Printf( "WARNING: unknown sys_cpustring '%s'\n", Dvar_GetString( "sys_cpustring" ) );
			cpuid = CPUID_GENERIC;
		}
	}
	Dvar_RegisterInt( "sys_cpuid", cpuid, 0, 0x7FFFFFFF, DVAR_LATCH );
	Com_Printf( "%s\n", Dvar_GetString( "sys_cpustring" ) );
#endif
	Dvar_RegisterString( "username", Sys_GetCurrentUser(), DVAR_ROM );

#ifndef DEDICATED
	IN_Init();		// FIXME: not in dedicated?
#endif
}


//=======================================================================

static char sys_crashLogPath[MAX_OSPATH] = "crash.log";

/*
==================
Sys_CrashAddress

Prints an address as if the exe were loaded at its preferred base, so that
"addr2line -f -e cod2rev_win64.exe <address>" resolves it.
==================
*/
static void Sys_CrashAddress( FILE *f, DWORD_PTR address )
{
	DWORD_PTR base = (DWORD_PTR)GetModuleHandle( NULL );
	const IMAGE_NT_HEADERS *nt = (const IMAGE_NT_HEADERS *)( base + ( (const IMAGE_DOS_HEADER *)base )->e_lfanew );

	if ( address >= base && address - base < nt->OptionalHeader.SizeOfImage )
		fprintf( f, " 0x%08llx", (unsigned long long)( address - base + nt->OptionalHeader.ImageBase ) );
	else
		fprintf( f, " (0x%08llx)", (unsigned long long)address );
}

/*
==================
Sys_CrashHandler

Writes the exception, the faulting address and the frame pointer chain to
stderr and crash.log, then lets Windows handle the crash as before.
==================
*/
static LONG WINAPI Sys_CrashHandler( EXCEPTION_POINTERS *info )
{
	const EXCEPTION_RECORD *rec = info->ExceptionRecord;
	FILE *files[2];
	char date[32];
	time_t now;
	int i;

	now = time( NULL );
	date[0] = 0;
	if ( localtime( &now ) )
		strftime( date, sizeof( date ), "%Y-%m-%d %H:%M:%S", localtime( &now ) );

	files[0] = stderr;
	files[1] = fopen( sys_crashLogPath, "a" );

	for ( i = 0; i < 2; i++ )
	{
		FILE *f = files[i];

		if ( !f )
			continue;

		fprintf( f, "\n----- Server crash: exception 0x%08lx at %s -----\n%s %s build %s\n",
		         rec->ExceptionCode, date, PRODUCT_VERSION, CPUSTRING, __DATE__ );

		if ( rec->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && rec->NumberParameters >= 2 )
		{
			fprintf( f, "%s of address 0x%08llx\n", rec->ExceptionInformation[0] == 8 ? "execute" :
			         rec->ExceptionInformation[0] ? "write" : "read", (unsigned long long)rec->ExceptionInformation[1] );
		}

		fprintf( f, "addresses:" );
#if defined __i386__ || defined _M_IX86
		const CONTEXT *ctx = info->ContextRecord;
		DWORD frame = ctx->Ebp;
		int j;

		Sys_CrashAddress( f, ctx->Eip );

		// the build keeps frame pointers, so ebp links the callers
		for ( j = 0; j < 32 && frame && !IsBadReadPtr( (void *)frame, 8 ); j++ )
		{
			Sys_CrashAddress( f, ( (DWORD *)frame )[1] );

			if ( ( (DWORD *)frame )[0] <= frame )
				break;

			frame = ( (DWORD *)frame )[0];
		}
#elif defined __x86_64__ || defined _M_X64
		// rbp does not link the callers on Windows x64; the unwind tables do
		CONTEXT ctx = *info->ContextRecord;
		int j;

		Sys_CrashAddress( f, ctx.Rip );

		for ( j = 0; j < 32; j++ )
		{
			DWORD64 base, frame;
			void *data;
			RUNTIME_FUNCTION *function = RtlLookupFunctionEntry( ctx.Rip, &base, NULL );

			if ( function )
			{
				RtlVirtualUnwind( UNW_FLAG_NHANDLER, base, ctx.Rip, function, &ctx, &data, &frame, NULL );
			}
			else // a function without a frame, or a call to a bad address
			{
				if ( IsBadReadPtr( (void *)ctx.Rsp, 8 ) )
					break;

				ctx.Rip = *(DWORD64 *)ctx.Rsp;
				ctx.Rsp += 8;
			}

			if ( !ctx.Rip )
				break;

			Sys_CrashAddress( f, ctx.Rip );
		}
#else
		Sys_CrashAddress( f, (DWORD_PTR)rec->ExceptionAddress );
#endif
		fprintf( f, "\n" );
		fflush( f );
	}

	if ( files[1] )
		fclose( files[1] );

	return EXCEPTION_CONTINUE_SEARCH;
}

/*
==================
Sys_SetCrashLogPath

Once the file system is up, crash.log goes next to the other logs.
==================
*/
static void Sys_SetCrashLogPath( void )
{
	extern dvar_t *fs_homepath;

	if ( fs_homepath && fs_homepath->current.string[0] )
		Com_sprintf( sys_crashLogPath, sizeof( sys_crashLogPath ), "%s\\crash.log", fs_homepath->current.string );
}

int	totalMsec, countMsec;

/*
==================
WinMain

==================
*/
int WINAPI WinMain (HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
	char		cwd[MAX_OSPATH];
	int			startTime, endTime;

    // should never get a previous instance in Win32
    if ( hPrevInstance ) {
        return 0;
	}

	g_wv.hInstance = hInstance;
	Q_strncpyz( sys_cmdline, lpCmdLine, sizeof( sys_cmdline ) );

	// no abort/retry/fail errors
	SetErrorMode( SEM_FAILCRITICALERRORS );
	SetUnhandledExceptionFilter( Sys_CrashHandler );

	Sys_InitMainThread();
	Dvar_Init();

	// done before Com/Sys_Init since we need this for error output
	Sys_CreateConsole();
	
	Sys_Milliseconds();

	Sys_InitStreamThread();

	Com_Init(sys_cmdline);
	Sys_SetCrashLogPath();

	_getcwd (cwd, sizeof(cwd));
	Com_Printf("Working directory: %s\n", cwd);

	// hide the early console since we've reached the point where we
	// have a working graphics subsystems
	if ( !com_dedicated->current.integer && !com_viewlog->current.integer ) {
		Sys_ShowConsole( 0, qfalse );
	}

    // main game loop
	while( 1 ) {
		// if not running as a game client, sleep a bit
		if ( g_wv.isMinimized || ( com_dedicated && com_dedicated->current.integer ) ) {
			Sleep( 5 );
		}

		// set low precision every frame, because some system calls
		// reset it arbitrarily
//		_controlfp( _PC_24, _MCW_PC );
//    _controlfp( -1, _MCW_EM  ); // no exceptions, even if some crappy
                                // syscall turns them back on!

		startTime = Sys_Milliseconds();

#ifndef DEDICATED
		// make sure mouse and joystick are only called once a frame
		IN_Frame();
#endif

		// run the game
		Com_Frame();

		endTime = Sys_Milliseconds();
		totalMsec += endTime - startTime;
		countMsec++;
	}

	// never gets here
}


