/*
 * Weak stubs for newlib symbols that some toolchain builds leave undefined.
 *
 * The openSUSE cross-arm-none-newlib nano library references _fputwc_r from
 * nano-vfprintf.c but does not ship it, so linking with -specs=nano.specs
 * fails. The firmware never prints wide characters, so a stub that fails is
 * sufficient. Declared weak so a toolchain that provides the real symbol
 * (e.g. the MSYS2 build) keeps using it.
 */
#include <reent.h>
#include <stdio.h>
#include <wchar.h>

__attribute__((weak)) wint_t _fputwc_r(struct _reent *ptr, wchar_t wc, FILE *fp)
{
	(void)ptr; (void)wc; (void)fp;
	return WEOF;
}
