/* Debug output on the SH-4's SCIF (the Dreamcast serial port).
 *
 * Sources: SCIF register addresses and bits (SCSMR2, SCBRR2, SCSCR2,
 * SCFTDR2, SCFSR2.TDFE/TEND, SCFCR2) - Renesas SH7750 Hardware Manual,
 * chapter "Serial Communication Interface with FIFO".
 */
#include <stdarg.h>
#include "bootrom.h"

#define SCSMR2  0xFFE80000
#define SCBRR2  0xFFE80004
#define SCSCR2  0xFFE80008
#define SCFTDR2 0xFFE8000C
#define SCFSR2  0xFFE80010
#define SCFCR2  0xFFE80018
#define SCSPTR2 0xFFE80020
#define SCLSR2  0xFFE80024

#define TDFE 0x20
#define TEND 0x40

void serial_init(void)
{
	REG16(SCSCR2) = 0;		/* TE=RE=0 while configuring */
	REG16(SCFCR2) = 0x06;		/* reset both FIFOs */
	REG16(SCSMR2) = 0;		/* 8N1, Pclk/1 */
	/* 57600 baud from the 50 MHz peripheral clock:
	 * N = Pclk / (32 * baud) - 1 = 26 (SH7750 manual, SCBRR formula). */
	REG8(SCBRR2) = 26;
	REG16(SCFCR2) = 0;		/* FIFOs running, no modem control */
	REG16(SCSPTR2) = 0;
	REG16(SCLSR2) = 0;
	REG16(SCSCR2) = 0x30;		/* TE | RE */
}

void serial_putc(char c)
{
	if (c == '\n')
		serial_putc('\r');
	for (int i = 0; i < 1000000 && !(REG16(SCFSR2) & TDFE); i++)
		;
	REG8(SCFTDR2) = (u8)c;
	REG16(SCFSR2) &= ~(TDFE | TEND);
}

void serial_puts(const char *s)
{
	while (*s)
		serial_putc(*s++);
}

void serial_hex(u32 v)
{
	for (int i = 28; i >= 0; i -= 4)
		serial_putc("0123456789abcdef"[(v >> i) & 15]);
}

void serial_dec(u32 v)
{
	char b[11];
	int n = 0;
	do {
		b[n++] = '0' + v % 10;
		v /= 10;
	} while (v);
	while (n)
		serial_putc(b[--n]);
}

/* %s %x (8 digits) %d (unsigned) %c - enough for boot messages. */
void dbg(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	serial_puts("[bootrom] ");
	for (; *fmt; fmt++) {
		if (*fmt != '%') {
			serial_putc(*fmt);
			continue;
		}
		switch (*++fmt) {
		case 's': serial_puts(va_arg(ap, const char *)); break;
		case 'x': serial_hex(va_arg(ap, u32)); break;
		case 'd': serial_dec(va_arg(ap, u32)); break;
		case 'c': serial_putc((char)va_arg(ap, int)); break;
		case '%': serial_putc('%'); break;
		default: return;
		}
	}
	va_end(ap);
}
