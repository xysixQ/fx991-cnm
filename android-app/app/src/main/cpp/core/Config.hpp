#pragma once

#include <cstdio>
#include <cstdarg>
#include <stdexcept>
#include <string>

#ifdef __GNUG__
# define FUNCTION_NAME __PRETTY_FUNCTION__
#else
# define FUNCTION_NAME __func__
#endif

namespace casioemu
{
	inline void panic_impl(const char *file, int line, const char *func, const char *format, ...)
	{
		char buffer[1024];
		std::snprintf(buffer, sizeof(buffer), "%s:%i: in %s: ", file, line, func);
		std::string message = buffer;
		va_list args;
		va_start(args, format);
		vsnprintf(buffer, sizeof(buffer), format, args);
		va_end(args);
		message += buffer;
		fprintf(stderr, "%s\n", buffer);
		throw std::runtime_error(message);
	}
}

#define PANIC(...) casioemu::panic_impl(__FILE__, __LINE__, FUNCTION_NAME, __VA_ARGS__)

#define MODEL_DEF_NAME "model.def"
