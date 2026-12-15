/* ------------------------------------------------------------------------ */
/* LHa for UNIX    															*/
/*				util.c (LHarc Util)										*/
/*																			*/
/*		Modified          		Nobutaka Watazaki							*/
/*																			*/
/*	Ver. 1.14 	Source All chagned				1995.01.14	N.Watazaki		*/
/* ------------------------------------------------------------------------ */
/* Additional upstream util.c history retained below. */
/*
 * util.c - part of LHa for UNIX Feb 26 1992 modified by Masaru Oki Mar  4
 * 1992 modified by Masaru Oki #ifndef USESTRCASECMP added. Mar 31 1992
 * modified by Masaru Oki #ifdef NOMEMSET added.
 */
#include "huf.h"

extern void *resource_alloc(unsigned int size);
extern void *resource_free(void *ptr);
extern char g_lha_bad_table_fmt[], g_lha_bad_table_suffix[];

/* Local game adaptation: 2048-byte binary copy; diagnostics return normally. */
long func_0000C990(void *f1, void *f2, long size, int crc_flg)
{
    unsigned short xsize;
    unsigned char *buf;
    long rsize = 0;

    if ((buf = resource_alloc(2048)) == 0)
        func_00023940(g_lha_bad_table_fmt, g_lha_diag_prefix,
                     g_lha_bad_table_suffix, g_lha_err_alloc);
    g_lha_crc = 0;
    while (size > 0) {
        xsize = (size > 2048) ? 2048 : size;
        if (boot_io_fread(buf, 1, xsize, f1) != xsize)
            func_00023940(g_lha_bad_table_fmt, g_lha_diag_prefix,
                         g_lha_bad_table_suffix, g_lha_err_read);
        if (f2) {
            if (boot_io_fwrite(buf, 1, xsize, f2) != xsize)
                func_00023940(g_lha_bad_table_fmt, g_lha_diag_prefix,
                             g_lha_bad_table_suffix, g_lha_err_write);
        }
        if (crc_flg) {
            calccrc(buf, xsize);
        }
        rsize += xsize;
        size -= xsize;
    }
    resource_free(buf);
    return rsize;
}
