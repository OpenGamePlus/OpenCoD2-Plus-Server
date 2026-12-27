#include "gsc_mysql.hpp"

#if LIBCOD_COMPILE_MYSQL == 1

#include "mysql/include/mysql.h"

#include <string>
#include <vector>

#define MAX_MYSQL_TASKS 512

struct mysql_async_task
{
	mysql_async_task *prev;
	mysql_async_task *next;
	int id;
	MYSQL_RES *result;
	bool done;
	bool started;
	bool save;
	char query[COD2_MAX_STRINGLENGTH + 1];
};

struct mysql_async_connection
{
	mysql_async_connection *prev;
	mysql_async_connection *next;
	mysql_async_task* task;
	MYSQL *connection;
};

mysql_async_connection *first_async_connection = NULL;
mysql_async_task *first_async_task = NULL;
MYSQL *cod_mysql_connection = NULL;

// A failed mysql_real_connect and mysql_store_result for a statement without
// rows give 0; the client library dereferences it, so it is refused here
static bool mysql_valid_handle(const char *function, intptr_t handle)
{
	if(handle != 0)
		return true;

	stackError("%s() handle is 0", function);
	stackPushUndefined();
	return false;
}

void *mysql_async_execute_query(void *input_c) //cannot be called from gsc, is threaded.
{
	mysql_async_connection *c = (mysql_async_connection *) input_c;
	MYSQL_RES *result = NULL;
	int res = mysql_query(c->connection, c->task->query);
	if(!res && c->task->save)
		result = mysql_store_result(c->connection);
	// the handler and the scripts read these under the lock
	Sys_EnterCriticalSection(CRITSECT_MYSQL);
	c->task->result = result;
	c->task->done = true;
	c->task = NULL;
	Sys_LeaveCriticalSection(CRITSECT_MYSQL);
	return NULL;
}

void *mysql_async_query_handler(void* input_nothing) //is threaded after initialize
{
	static bool started = false;
	if(started)
	{
		Com_DPrintf("mysql_async_query_handler() async handler already started. Returning\n");
		return NULL;
	}
	started = true;
	mysql_async_connection *c = first_async_connection;
	if(c == NULL)
	{
		Com_DPrintf("mysql_async_query_handler() async handler started before any connection was initialized\n"); //this should never happen
		started = false;
		return NULL;
	}
	mysql_async_task *q;
	while(true)
	{
		Sys_EnterCriticalSection(CRITSECT_MYSQL);
		q = first_async_task;
		c = first_async_connection;
		while(q != NULL)
		{
			if(!q->started)
			{
				while(c != NULL && c->task != NULL)
					c = c->next;
				if(c == NULL)
				{
					//out of free connections
					break;
				}
				q->started = true;
				c->task = q;
				threadid_t query_doer;
				Sys_CreateNewThread(mysql_async_execute_query, &query_doer, c);
				c = c->next;
			}
			q = q->next;
		}
		Sys_LeaveCriticalSection(CRITSECT_MYSQL);
		Sys_SleepMSec(10);
	}
	return NULL;
}

// Without timeouts a database that stops answering hangs the main thread on
// connect and a worker for good on a query
static void mysql_set_options(MYSQL *connection)
{
	bool reconnect = true;
	unsigned int connectTimeout = 5, ioTimeout = 30;
	mysql_options(connection, MYSQL_OPT_RECONNECT, &reconnect);
	mysql_options(connection, MYSQL_OPT_CONNECT_TIMEOUT, &connectTimeout);
	mysql_options(connection, MYSQL_OPT_READ_TIMEOUT, &ioTimeout);
	mysql_options(connection, MYSQL_OPT_WRITE_TIMEOUT, &ioTimeout);
}

int mysql_async_query_initializer(const char *sql, bool save) //cannot be called from gsc, helper function
{
	static int id = 0;
	int count = 1;
	Sys_EnterCriticalSection(CRITSECT_MYSQL);
	mysql_async_task *current = first_async_task;
	while(current != NULL && current->next != NULL)
	{
		current = current->next;
		count++;
	}
	if(count >= MAX_MYSQL_TASKS)
	{
		Sys_LeaveCriticalSection(CRITSECT_MYSQL);
		return 0;
	}
	id++;
	mysql_async_task *newtask = new mysql_async_task;
	newtask->id = id;
	strncpy(newtask->query, sql, COD2_MAX_STRINGLENGTH - 1);
	newtask->query[COD2_MAX_STRINGLENGTH - 1] = '\0';
	newtask->prev = current;
	newtask->result = NULL;
	newtask->save = save;
	newtask->done = false;
	newtask->next = NULL;
	newtask->started = false;
	if(current != NULL)
		current->next = newtask;
	else
		first_async_task = newtask;
	Sys_LeaveCriticalSection(CRITSECT_MYSQL);
	return id;
}

void gsc_mysql_async_create_query_nosave()
{
	const char *query;
	if ( ! stackGetParams("s", &query))
	{
		stackError("gsc_mysql_async_create_query_nosave() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	int id = mysql_async_query_initializer(query, false);
	if (!id)
	{
		stackError("gsc_mysql_async_create_query_nosave() queue is full, max is %d", MAX_MYSQL_TASKS);
		stackPushUndefined();
		return;
	}
	stackPushInt(id);
	return;
}

void gsc_mysql_async_create_query()
{
	const char *query;
	if ( ! stackGetParams("s", &query))
	{
		stackError("gsc_mysql_async_create_query() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	int id = mysql_async_query_initializer(query, true);
	if (!id)
	{
		stackError("gsc_mysql_async_create_query() queue is full, max is %d", MAX_MYSQL_TASKS);
		stackPushUndefined();
		return;
	}
	stackPushInt(id);
	return;
}

void gsc_mysql_async_getdone_list()
{
	Sys_EnterCriticalSection(CRITSECT_MYSQL);
	mysql_async_task *current = first_async_task;
	stackPushArray();
	while(current != NULL)
	{
		if(current->done)
		{
			stackPushInt((int)current->id);
			stackPushArrayLast();
		}
		current = current->next;
	}
	Sys_LeaveCriticalSection(CRITSECT_MYSQL);
}

void gsc_mysql_async_getresult_and_free() //same as above, but takes the id of a function instead and returns 0 (not done), undefined (not found) or the mem address of result
{
	int id;
	if(!stackGetParams("i", &id))
	{
		stackError("gsc_mysql_async_getresult_and_free() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	Sys_EnterCriticalSection(CRITSECT_MYSQL);
	mysql_async_task *c = first_async_task;
	if(c != NULL)
	{
		while(c != NULL && c->id != id)
			c = c->next;
	}
	if(c != NULL)
	{
		if(!c->done)
		{
			stackPushUndefined(); //should never happend, query not done yet
			Sys_LeaveCriticalSection(CRITSECT_MYSQL);
			return;
		}
		if(c->next != NULL)
			c->next->prev = c->prev;
		if(c->prev != NULL)
			c->prev->next = c->next;
		else
			first_async_task = c->next;
		if(c->save)
		{
			stackPushInt64((intptr_t)c->result);
		}
		else
			stackPushInt(0);
		delete c;
		Sys_LeaveCriticalSection(CRITSECT_MYSQL);
		return;
	}
	else
	{
		stackError("gsc_mysql_async_getresult_and_free() mysql async query id not found");
		stackPushUndefined();
		Sys_LeaveCriticalSection(CRITSECT_MYSQL);
		return;
	}
}

void gsc_mysql_async_initializer()//returns array with mysql connection handlers
{
	if(first_async_connection != NULL)
	{
		Com_DPrintf("gsc_mysql_async_initializer() async mysql already initialized. Returning before adding additional connections\n");
		stackPushUndefined();
		return;
	}

	int port, connection_count;
	const char *host, *user, *pass, *db;

	if ( ! stackGetParams("ssssii", &host, &user, &pass, &db, &port, &connection_count))
	{
		stackError("gsc_mysql_async_initializer() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	if(connection_count <= 0)
	{
		stackError("gsc_mysql_async_initializer() need a positive connection_count in mysql_async_initializer");
		stackPushUndefined();
		return;
	}
	int i;
	MYSQL **connections = new MYSQL *[connection_count];
	// connect them all first: the workers must never get a failed handle
	for(i = 0; i < connection_count; i++)
	{
		connections[i] = mysql_init(NULL);
		if(connections[i] != NULL)
		{
			mysql_set_options(connections[i]);
			if(mysql_real_connect(connections[i], host, user, pass, db, port, NULL, 0) != NULL)
				continue;
		}
		char error[COD2_MAX_STRINGLENGTH];
		I_strncpyz(error, connections[i] != NULL ? mysql_error(connections[i]) : "out of memory", sizeof(error));
		for(int j = 0; j <= i; j++)
		{
			if(connections[j] != NULL)
				mysql_close(connections[j]);
		}
		delete[] connections;
		stackError("gsc_mysql_async_initializer() connection %d failed: %s", i, error);
		stackPushUndefined();
		return;
	}
	stackPushArray();
	mysql_async_connection *current = first_async_connection;
	for(i = 0; i < connection_count; i++)
	{
		mysql_async_connection *newconnection = new mysql_async_connection;
		newconnection->next = NULL;
		newconnection->connection = connections[i];
		newconnection->task = NULL;
		if(current == NULL)
		{
			newconnection->prev = NULL;
			first_async_connection = newconnection;
		}
		else
		{
			while(current->next != NULL)
				current = current->next;
			current->next = newconnection;
			newconnection->prev = current;
		}
		current = newconnection;
		stackPushInt64((intptr_t)newconnection->connection);
		stackPushArrayLast();
	}
	delete[] connections;
	threadid_t async_handler;
	Sys_CreateNewThread(mysql_async_query_handler, &async_handler, NULL);
}

void gsc_mysql_init()
{
	MYSQL *my = mysql_init(NULL);
	stackPushInt64((intptr_t)my);
}

void gsc_mysql_reuse_connection()
{
	if(cod_mysql_connection == NULL)
	{
		stackPushUndefined();
		return;
	}
	else
	{
		stackPushInt64((intptr_t)cod_mysql_connection);
		return;
	}
}

void gsc_mysql_real_connect()
{
	intptr_t mysql;
	int port;
	const char *host, *user, *pass, *db;

	if ( ! stackGetParams("lssssi", &mysql, &host, &user, &pass, &db, &port))
	{
		stackError("gsc_mysql_real_connect() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_real_connect", mysql))
		return;

	// options go before connecting, and a failed connect returns NULL
	// rather than the handle, which stays the script's to close
	mysql_set_options((MYSQL *)mysql);
	if(mysql_real_connect((MYSQL *)mysql, host, user, pass, db, port, NULL, 0) == NULL)
	{
		Com_Printf("gsc_mysql_real_connect() failed: %s\n", mysql_error((MYSQL *)mysql));
		stackPushInt64(0);
		return;
	}
	if(cod_mysql_connection == NULL)
		cod_mysql_connection = (MYSQL*) mysql;
	stackPushInt64(mysql);
}

void gsc_mysql_close()
{
	intptr_t mysql;

	if ( ! stackGetParams("l", &mysql))
	{
		stackError("gsc_mysql_close() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_close", mysql))
		return;

	// mysql_reuse_connection must not hand out a closed connection
	if((MYSQL *)mysql == cod_mysql_connection)
		cod_mysql_connection = NULL;
	mysql_close((MYSQL *)mysql);
	stackPushInt(0);
}

void gsc_mysql_query()
{
	intptr_t mysql;
	const char *query;

	if ( ! stackGetParams("ls", &mysql, &query))
	{
		stackError("gsc_mysql_query() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_query", mysql))
		return;

	int ret = mysql_query((MYSQL *)mysql, query);
	stackPushInt(ret);
}

void gsc_mysql_errno()
{
	intptr_t mysql;

	if ( ! stackGetParams("l", &mysql))
	{
		stackError("gsc_mysql_errno() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_errno", mysql))
		return;

	int ret = mysql_errno((MYSQL *)mysql);
	stackPushInt(ret);
}

void gsc_mysql_error()
{
	intptr_t mysql;

	if ( ! stackGetParams("l", &mysql))
	{
		stackError("gsc_mysql_error() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_error", mysql))
		return;

	char *ret = (char *)mysql_error((MYSQL *)mysql);
	stackPushString(ret);
}

void gsc_mysql_affected_rows()
{
	intptr_t mysql;

	if ( ! stackGetParams("l", &mysql))
	{
		stackError("gsc_mysql_affected_rows() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_affected_rows", mysql))
		return;

	int ret = mysql_affected_rows((MYSQL *)mysql);
	stackPushInt(ret);
}

void gsc_mysql_store_result()
{
	intptr_t mysql;

	if ( ! stackGetParams("l", &mysql))
	{
		stackError("gsc_mysql_store_result() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_store_result", mysql))
		return;

	stackPushInt64((intptr_t)mysql_store_result((MYSQL *)mysql));
}

void gsc_mysql_num_rows()
{
	intptr_t result;

	if ( ! stackGetParams("l", &result))
	{
		stackError("gsc_mysql_num_rows() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_num_rows", result))
		return;

	int ret = mysql_num_rows((MYSQL_RES *)result);
	stackPushInt(ret);
}

void gsc_mysql_num_fields()
{
	intptr_t result;

	if ( ! stackGetParams("l", &result))
	{
		stackError("gsc_mysql_num_fields() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_num_fields", result))
		return;

	int ret = mysql_num_fields((MYSQL_RES *)result);
	stackPushInt(ret);
}

void gsc_mysql_field_seek()
{
	intptr_t result;
	int offset;

	if ( ! stackGetParams("li", &result, &offset))
	{
		stackError("gsc_mysql_field_seek() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_field_seek", result))
		return;

	int ret = mysql_field_seek((MYSQL_RES *)result, offset);
	stackPushInt(ret);
}

void gsc_mysql_fetch_field()
{
	intptr_t result;

	if ( ! stackGetParams("l", &result))
	{
		stackError("gsc_mysql_fetch_field() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_fetch_field", result))
		return;

	MYSQL_FIELD *field = mysql_fetch_field((MYSQL_RES *)result);
	if (field == NULL)
	{
		stackPushUndefined();
		return;
	}
	char *ret = field->name;
	stackPushString(ret);
}

void gsc_mysql_fetch_row()
{
	intptr_t result;

	if ( ! stackGetParams("l", &result))
	{
		stackError("gsc_mysql_fetch_row() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_fetch_row", result))
		return;

	MYSQL_ROW row = mysql_fetch_row((MYSQL_RES *)result);
	if (!row)
	{
		stackPushUndefined();
		return;
	}

	bool fits = true;

	// the vector has a scope of its own, as stackError leaves with a longjmp
	{
		int numfields = mysql_num_fields((MYSQL_RES *)result);
		std::vector<unsigned int> held(numfields); // 0 is a NULL

		for (int i=0; fits && i<numfields; i++)
		{
			// a string of 64 KB would end the map
			if (row[i] != NULL)
				fits = stackHoldString(std::string(row[i], strnlen(row[i], 64999)).c_str(), &held[i]);
		}

		if (fits)
			stackPushArray();

		for (int i=0; i<numfields; i++)
		{
			if (!fits)
			{
				if (held[i])
					SL_RemoveRefToString(held[i]);
				continue;
			}

			if (held[i])
				stackPushHeldString(held[i]);
			else
				stackPushUndefined();

			stackPushArrayLast();
		}
	}

	if (!fits)
	{
		stackError("gsc_mysql_fetch_row() not enough script string memory for the row");
		stackPushUndefined();
	}
}

void gsc_mysql_free_result()
{
	intptr_t result;

	if ( ! stackGetParams("l", &result))
	{
		stackError("gsc_mysql_free_result() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	if(!mysql_valid_handle("gsc_mysql_free_result", result))
		return;
	mysql_free_result((MYSQL_RES *)result);
	stackPushUndefined();
}

void gsc_mysql_real_escape_string()
{
	intptr_t mysql;
	const char *str;

	if ( ! stackGetParams("ls", &mysql, &str))
	{
		stackError("gsc_mysql_real_escape_string() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	if(!mysql_valid_handle("gsc_mysql_real_escape_string", mysql))
		return;

	char *to = (char *) malloc(strlen(str) * 2 + 1);
	mysql_real_escape_string((MYSQL *)mysql, to, str, strlen(str));

	// not cut short: half an escaped quote would end the SQL string
	if (!stackStringFits(to))
	{
		free(to);
		stackError("gsc_mysql_real_escape_string() result is over %d characters or the script string memory", STACK_MAX_STRING);
		stackPushUndefined();
		return;
	}

	stackPushString(to);
	free(to);
}

#endif
