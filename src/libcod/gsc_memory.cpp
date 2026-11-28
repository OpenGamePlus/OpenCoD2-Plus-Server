#include "gsc_memory.hpp"

#if LIBCOD_COMPILE_MEMORY == 1

void gsc_memory_malloc()
{
	int bytes;

	if ( ! stackGetParams("i", &bytes))
	{
		stackError("gsc_memory_malloc() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	stackPushInt64((intptr_t)malloc(bytes));
}

void gsc_memory_free()
{
	intptr_t memory;

	if ( ! stackGetParams("l", &memory))
	{
		stackError("gsc_memory_free() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	free((void*)memory);
	stackPushInt(0);
}

void gsc_memory_int_get()
{
	intptr_t memory;

	if ( ! stackGetParams("l", &memory))
	{
		stackError("gsc_memory_int_get() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	stackPushInt64(*(int*)memory);
}

void gsc_memory_int_set()
{
	intptr_t memory;
	int value;

	if ( ! stackGetParams("li", &memory, &value))
	{
		stackError("gsc_memory_int_set() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	*(int*)memory = value;
	stackPushInt(1);
}

void gsc_memory_memset()
{
	intptr_t memory;
	int value, bytes;

	if ( ! stackGetParams("lii", &memory, &value, &bytes))
	{
		stackError("gsc_memory_memset() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}

	memset((void*)memory, value, bytes);
	stackPushInt(1);
}

#include <vector>
struct binarybuffer
{
	intptr_t address;
	int pos;
	std::vector<char *> *strings;
};

void gsc_binarybuffer_new()
{
	intptr_t address;
	if ( ! stackGetParams("l", &address))
	{
		stackError("gsc_binarybuffer_new() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	struct binarybuffer *bb = (struct binarybuffer *)malloc(sizeof(struct binarybuffer));
	bb->address = address;
	bb->pos = 0;
	bb->strings = new std::vector<char *>();
	stackPushInt64((intptr_t)bb);
}

void gsc_binarybuffer_free()
{
	struct binarybuffer *bb;
	if ( ! stackGetParams("l", &bb))
	{
		stackError("gsc_binarybuffer_free() argument is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	for (std::vector<char *>::const_iterator i = bb->strings->begin(); i != bb->strings->end(); i++)
		free(*i);
	delete bb->strings;
	free(bb);
	stackPushInt(1);
}

void gsc_binarybuffer_seek()
{
	struct binarybuffer *bb;
	int pos;
	if ( ! stackGetParams("li", &bb, &pos))
	{
		stackError("gsc_binarybuffer_seek() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	bb->pos = pos;
	stackPushInt(1);
}

void gsc_binarybuffer_write()
{
	struct binarybuffer *bb;
	const char *type;
	if ( ! stackGetParams("ls", &bb, &type))
	{
		stackError("gsc_binarybuffer_write() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	switch (type[0])
	{
	case 'i':
	{
		int tmp_int;
		if (!stackGetParamInt(2, &tmp_int))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		*(int *)(bb->address + bb->pos) = tmp_int;
		bb->pos += sizeof(int);
		break;
	}
	case 'f':
	{
		float tmp_float;
		if (!stackGetParamFloat(2, &tmp_float))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		*(float *)(bb->address + bb->pos) = tmp_float;
		bb->pos += sizeof(float);
		break;
	}
	case 'd':
	{
		float tmp_float;
		if (!stackGetParamFloat(2, &tmp_float))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		*(double *)(bb->address + bb->pos) = (double)tmp_float;
		bb->pos += sizeof(vec2_t);
		break;
	}
	case 's':
	{
		const char *tmp_str;
		if (!stackGetParamString(2, &tmp_str))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		char *copy = (char *)malloc(strlen(tmp_str) + 1);
		strcpy(copy, tmp_str);
		bb->strings->push_back(copy);
		*(char **)(bb->address + bb->pos) = copy;
		bb->pos += sizeof(const char *);
		break;
	}
	case 'c':
	{
		const char *tmp_str;
		if (!stackGetParamString(2, &tmp_str))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		*(char *)(bb->address + bb->pos) = tmp_str[0];
		bb->pos += sizeof(char);
		break;
	}
	case 'v':
	{
		float tmp_vector[3];
		if (!stackGetParamVector(2, tmp_vector))
		{
			stackError("gsc_binarybuffer_write() value is undefined or has a wrong type for '%c'", type[0]);
			stackPushUndefined();
			return;
		}
		*(float *)(bb->address + bb->pos + 0) = tmp_vector[0];
		*(float *)(bb->address + bb->pos + 4) = tmp_vector[1];
		*(float *)(bb->address + bb->pos + 8) = tmp_vector[2];
		bb->pos += sizeof(vec3_t);
		break;
	}
	}
	stackPushInt(1);
}

void gsc_binarybuffer_read()
{
	struct binarybuffer *bb;
	const char *type;
	if ( ! stackGetParams("ls", &bb, &type))
	{
		stackError("gsc_binarybuffer_read() one or more arguments is undefined or has a wrong type");
		stackPushUndefined();
		return;
	}
	switch (type[0])
	{
	case 'i':
	{
		int tmp_int;
		tmp_int = *(int *)(bb->address + bb->pos);
		bb->pos += sizeof(int);
		stackPushInt(tmp_int);
		return;
	}
	case 'f':
	{
		float tmp_float;
		tmp_float = *(float *)(bb->address + bb->pos);
		bb->pos += sizeof(float);
		stackPushFloat(tmp_float);
		return;
	}
	case 'd':
	{
		float tmp_float;
		tmp_float = (float)*(double *)(bb->address + bb->pos);
		bb->pos += sizeof(vec2_t);
		stackPushFloat(tmp_float);
		return;
	}
	case 's':
	{
		char *tmp_str;
		tmp_str = *(char **)(bb->address + bb->pos);
		bb->pos += sizeof(char *);
		stackPushString(tmp_str);
		return;
	}
	case 'c':
	{
		char tmp_str[2];
		tmp_str[0] = *(char *)(bb->address + bb->pos);
		tmp_str[1] = '\0';
		bb->pos += sizeof(char);
		stackPushString(tmp_str);
		return;
	}
	case 'v':
	{
		float *tmp_vector;
		tmp_vector = (float *)(bb->address + bb->pos + 0);
		bb->pos += sizeof(vec3_t);
		stackPushVector(tmp_vector);
		return;
	}
	}
	stackPushUndefined();
}
#endif
