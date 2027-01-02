/* SPDX-License-Identifier: AGPL-3.0-only */
/* sprintf, snprintf y vsnprintf con lo que usa este firmware, en lugar de external/printf/printf.c:
 *   %d %i %u %o %X %c %s %%, ancho, ceros a la izquierda, el espacio en lugar del + y precision en %s (.N o .*) */
#include <stdarg.h>

#include "external/printf/printf.h"

static unsigned int number(const char **f)
{
	unsigned int n = 0;
	while (**f >= '0' && **f <= '9')
		n = n * 10 + *(*f)++ - '0';
	return n;
}

int vsnprintf_(char *out, size_t size, const char *f, va_list va)
{
	size_t n = 0;

	for (; *f; f++) {
		char         tmp[11];              // signo y 10 cifras
		const char  *s     = f;
		unsigned int len   = 1;
		unsigned int width = 0;
		unsigned int max   = ~0u;
		char         pad   = ' ';
		char         sign  = 0;

		if (*f == '%') {
			if (*++f == ' ')
				sign = *f++;
			if (*f == '0')
				pad = '0';
			width = number(&f);
			if (*f == '.') {
				if (*++f == '*') {
					max = va_arg(va, int);
					f++;
				} else
					max = number(&f);
			}
			s = f;                         // %%
			if (*f == 's') {
				s = va_arg(va, const char *);
				for (len = 0; len < max && s[len]; len++) {}
			} else if (*f == 'c') {
				tmp[0] = va_arg(va, int);
				s = tmp;
			} else if (*f != '%') {
				const unsigned int base = (*f == 'X') ? 16 : (*f == 'o') ? 8 : 10;
				unsigned int v   = va_arg(va, unsigned int);
				char        *p   = tmp + sizeof(tmp);
				if (*f != 'd' && *f != 'i')
					sign = 0;
				else if ((int)v < 0) {
					sign = '-';
					v = -v;
				}
				do {
					*--p = "0123456789ABCDEF"[v % base];
					v /= base;
				} while (v);
				if (sign && pad == '0') {      // el signo va delante de los ceros
					if (n + 1 < size)
						out[n] = sign;
					n++;
					if (width)
						width--;
				} else if (sign)
					*--p = sign;
				s   = p;
				len = tmp + sizeof(tmp) - p;
			}
		}
		for (; width > len; width--, n++)
			if (n + 1 < size)
				out[n] = pad;
		for (; len; len--, n++, s++)
			if (n + 1 < size)
				out[n] = *s;
	}
	if (size)
		out[n < size ? n : size - 1] = 0;
	return n;
}

int sprintf_(char *buffer, const char *f, ...)
{
	va_list va;
	va_start(va, f);
	const int n = vsnprintf_(buffer, ~(size_t)0, f, va);
	va_end(va);
	return n;
}

int snprintf_(char *buffer, size_t count, const char *f, ...)
{
	va_list va;
	va_start(va, f);
	const int n = vsnprintf_(buffer, count, f, va);
	va_end(va);
	return n;
}
