/*
 * save and restore routines
 *
 * @(#)save.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>
#include "rogue.h"

typedef struct stat STAT;

extern char version[], encstr[], *strerror();
#include <errno.h>

STAT sbuf;

/*
 * save_it:
 *	Ask where to save the game, and save it.  save_game() in rg.c is
 *	the S command, and asks this.
 */
save_it()
{
    register FILE *savef;
    register int c;
    char buf[80];

    /*
     * get file name
     */
    mpos = 0;
    if (file_name[0] != '\0')
    {
	msg("Save file (\"%s\")? ", file_name);
	do
	{
	    c = readchar();
	} while (c != 'n' && c != 'N' && c != 'y' && c != 'Y');
	mpos = 0;
	if (c == 'y' || c == 'Y')
	{
	    msg("File name: %s", file_name);
	    goto gotfile;
	}
    }

    do
    {
	msg("File name: ");
	mpos = 0;
	buf[0] = '\0';
	if (get_str(buf, cw) == QUIT)
	{
	    msg("");
	    return FALSE;
	}
	if (buf[0] == '~' && strlen(home) + strlen(buf) < sizeof buf)
	{
	    strcpy(prbuf, buf[1] == '/' ? buf + 2 : buf + 1);
	    strcpy(buf, home);		/* a file in the home directory */
	    strcat(buf, prbuf);
	}
	strcpy(file_name, buf);
gotfile:
	if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	    unlink(file_name);
	c = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400);
	if ((savef = c < 0 ? NULL : fdopen(c, "w")) == NULL)
	    msg(strerror(errno));	/* fake perror() */
    } while (savef == NULL);

    if (save_file(savef))
	return TRUE;
    c = errno;
    unlink(file_name);
    msg(strerror(c));
    return FALSE;
}

/*
 * end the game on a hangup, a fault or the end of the input.
 * Nothing is saved: only an S saves the game
 */
auto_save()
{
    register FILE *savef;
    register int i;

    if (rg_playing())		/* a file being played back is cut short */
	rg_refuse("Sorry, saved game was not played back.");
    file_name[0] = '\0';		/* only an S saves the game */
    if (stat(file_name, &sbuf) >= 0 && (sbuf.st_mode & S_IFMT) == S_IFREG)
	unlink(file_name);
    if (file_name[0] != '\0'
	&& (i = open(file_name, O_WRONLY|O_CREAT|O_EXCL, 0400)) >= 0
	&& (savef = fdopen(i, "w")) != NULL
	&& !save_file(savef))
	    unlink(file_name);
    exit(1);
}

/*
 * write the saved game on the file
 */
save_file(savef)
register FILE *savef;
{
    register int i;

    wmove(cw, LINES-1, 0);
    draw(cw);
    i = !rg_save(savef);
    if (fclose(savef) == EOF || i)
	return FALSE;
    return TRUE;
}

restore(file, envp)
register char *file;
char **envp;
{
    register int inf;
    extern char **environ;
    char buf[80];
    STAT sbuf2;

    if (strcmp(file, "-r") == 0)
	file = file_name;
    if ((inf = open(file, O_RDONLY|O_NONBLOCK)) < 0
	|| fstat(inf, &sbuf2) < 0)
    {
	perror(file);
	return FALSE;
    }

    fflush(stdout);
    if (encread(buf, strlen(version) + 1, inf) != strlen(version) + 1
	|| strcmp(buf, version) != 0)
    {
	printf("Sorry, saved game is out of date.\n");
	return FALSE;
    }

    lseek(inf, 0L, 0);
    if (!rg_load(inf, (long) sbuf2.st_size))
	return FALSE;
    /*
     * we do not close the file so that we will have a hold of the
     * inode for as long as possible
     */

    /*
     * defeat multiple restarting from the same place
     */
    if (!wizard && sbuf2.st_nlink != 1 && !rg_checking())
    {
	printf("Cannot restore from a linked file\n");
	return FALSE;
    }

    environ = envp;
    if (file != file_name && strlen(file) < sizeof file_name)
	strcpy(file_name, file);
    return rg_play(file, inf, sbuf2.st_mtime);
}

/*
 * perform an encrypted write
 */
encwrite(start, size, outf)
register char *start;
unsigned int size;
register FILE *outf;
{
    register char *ep;

    ep = encstr;

    while (size--)
    {
	if (*ep == '\0')
	    ep = encstr;
	putc(*start++ ^ *ep++, outf);
    }
}

/*
 * perform an encrypted read
 */
encread(start, size, inf)
register char *start;
unsigned int size;
register int inf;
{
    register char *ep;
    register int read_size, got = 0;

    for (read_size = 0; read_size < size; read_size += got)
	if ((got = read(inf, start + read_size, size - read_size)) <= 0)
	    break;
    if (got < 0 || read_size == 0)
	return got;

    ep = encstr;

    while (size--)
    {
	if (*ep == '\0')
	    ep = encstr;
	*start++ ^= *ep++;
    }
    return read_size;
}
