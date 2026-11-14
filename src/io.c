/*
 * Various input/output functions
 *
 * @(#)io.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include "rogue.h"

/*
 * msg:
 *	Display a message at the top of the screen.
 */
/*VARARGS1*/
msg(char *fmt, ...)
{
    va_list ap;
    char msgbuf[512];
    register char *ep, *cp;

    /*
     * if the string is "", just clear the line
     */
    if (*fmt == '\0')
    {
	wmove(cw, 0, 0);
	wclrtoeol(cw);
	mpos = 0;
	return;
    }
    /*
     * otherwise add to the message and flush it out
     */
    va_start(ap, fmt);
    vsprintf(msgbuf, fmt, ap);
    va_end(ap);
    ep = msgbuf;
    while (*ep)
    {
	if (*ep == '\n')
	{
	    *ep = '\0';
	    ep--;
	}
	ep++;
    }
    /*
     * Each character takes one column: tabs become spaces and
     * anything else that does not print a ?
     */
    cp = huh;
    for (ep = msgbuf; *ep != '\0' && cp < &huh[sizeof huh - 8]; ep++)
	if (*ep == '\t')
	    do
		*cp++ = ' ';
	    while ((cp - huh) % 8 != 0);
	else if (*ep < ' ' || *ep > '~')
	    *cp++ = '?';
	else
	    *cp++ = *ep;
    *cp = '\0';
    strcpy(msgbuf, huh);
    if (mpos)
    {
	wmove(cw, 0, mpos > COLS - 8 ? COLS - 8 : mpos);
	waddstr(cw, "--More--");
	draw(cw);
	wait_for(' ');
    }
    if (strlen(msgbuf) > COLS - 1)
	msgbuf[COLS - 1] = '\0';
    mvwaddstr(cw, 0, 0, msgbuf);
    wclrtoeol(cw);
    mpos = strlen(msgbuf);
    draw(cw);
}

/*
 * step_ok:
 *	returns true if it is ok to step on ch
 */
step_ok(ch)
{
    switch (ch)
    {
	case FLOOR:
	case PASSAGE:
	case DOOR:
	case STAIRS:
	case TRAP:
	case GOLD:
	case POTION:
	case SCROLL:
	case FOOD:
	case WEAPON:
	case ARMOR:
	case AMULET:
	    return TRUE;
	default:
	    return FALSE;
    }
}

/*
 * readchar:
 *	flushes stdout so that screen is up to date and then returns
 *	getchar.
 */
readchar()
{
    char c;
    register int cnt = 0;

    if (rg_replay(&c))
	return c;
    fflush(stdout);
    keep_scr();
    for (errno = 0; read(0, &c, 1) <= 0; errno = 0)
	if (errno == EINTR)
	    keep_scr();
	else if (cnt++ > 100)	/* if we are getting infinite EOFs */
	    auto_save();	/* end the game */
	else if (errno == EAGAIN)
	    fcntl(0, F_SETFL, fcntl(0, F_GETFL, 0) & ~O_NONBLOCK);
    rg_key(c);
    return c;
}

/*
 * status:
 *	Display the important stats line.  Keep the cursor where it was.
 */
status()
{
    register int oy, ox, temp;
    char buf[512];
    static int hpwidth = 0;
    static int s_lvl = -1, s_pur, s_hp = -1, s_str, s_add, s_ac;
    static int s_exp;

    /*
     * If nothing has changed since the last status, don't
     * bother.
     */
    if (s_hp == pstats.s_hpt && s_exp == pstats.s_exp && s_pur == purse
	&& s_ac == (cur_armor != NULL ? cur_armor->o_ac : pstats.s_arm)
	&& s_str == pstats.s_str.st_str && s_add == pstats.s_str.st_add
	&& s_lvl == level)
	    return;

    getyx(cw, oy, ox);
    if (s_hp != max_hp)
    {
	temp = s_hp = max_hp;
	for (hpwidth = 0; temp; hpwidth++)
	    temp /= 10;
    }
    if (pstats.s_str.st_add == 0)
    {
	sprintf(buf,
	    "Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %-2d  Ac: %-2d  Exp: %d/%ld",
	    level, purse, hpwidth, pstats.s_hpt, hpwidth, max_hp,
	    pstats.s_str.st_str,
	    cur_armor != NULL ? cur_armor->o_ac : pstats.s_arm, pstats.s_lvl,
	    pstats.s_exp);
    }
    else
    {
	sprintf(buf,
	    "Level: %d  Gold: %-5d  Hp: %*d(%*d)  Str: %-2d/%-2d  Ac: %-2d  Exp: %d/%ld",
	    level, purse, hpwidth, pstats.s_hpt, hpwidth, max_hp,
	    pstats.s_str.st_str, pstats.s_str.st_add,
	    cur_armor != NULL ? cur_armor->o_ac : pstats.s_arm, pstats.s_lvl,
	    pstats.s_exp);
    }
    /*
     * Save old status
     */
    s_lvl = level;
    s_pur = purse;
    s_hp = pstats.s_hpt;
    s_str = pstats.s_str.st_str;
    s_add = pstats.s_str.st_add;
    s_exp = pstats.s_exp;
    s_ac = (cur_armor != NULL ? cur_armor->o_ac : pstats.s_arm);
    wmove(cw, LINES - 1, 0);
    wclrtoeol(cw);
    mvwaddnstr(cw, LINES - 1, 0, buf, COLS - 1);
    wmove(cw, oy, ox);
}

/*
 * wait_for
 *	Sit around until the guy types the right key
 */
wait_for(ch)
register char ch;
{
    register char c;

    if (ch == '\n')
	while ((c = readchar()) != '\n' && c != '\r')
	    continue;
    else
	while (readchar() != ch)
	    continue;
}

/*
 * show_win:
 *	function used to display a window and wait before returning
 */
show_win(scr, message)
register WINDOW *scr;
char *message;
{
    mvwaddstr(scr, 0, 0, message);
    touchwin(scr);
    wmove(scr, hero.y, hero.x);
    draw(scr);
    wait_for(' ');
    clearok(cw, TRUE);
    touchwin(cw);
}

/*
 * keep_scr:
 *	A curses that goes by the window is left with a screen of the
 *	wrong size when the window changes, and makes it over, empty,
 *	when the game comes back from a shell or from being stopped.
 *	stdscr holds the level, so keep the library's screen the size
 *	of the window, but no smaller than the game's, keep a copy of
 *	stdscr, and put that back whenever it has been made over.
 *	ncurses keeps what is on its screen when it changes its size,
 *	and there this does nothing.  LINES and COLS are the library's
 *	own from here on.
 */
#undef LINES
#undef COLS

keep_scr()
{
    static int ky, kx;
    register int y, x;

#ifdef NCURSES_VERSION
    return;
#endif
    if (kw == NULL)
    {
	kw = newwin(rg_lines, rg_cols, 0, 0);
	getmaxyx(stdscr, ky, kx);
    }
    if (LINES < rg_lines)
	LINES = rg_lines;
    if (COLS < rg_cols)
	COLS = rg_cols;
    getmaxyx(curscr, y, x);
    if (y != LINES || x != COLS)
    {
	wresize(curscr, LINES, COLS);
	wresize(stdscr, LINES, COLS);
	ky = 0;
    }
    getmaxyx(stdscr, y, x);
    if (y == ky && x == kx)
	overwrite(stdscr, kw);
    else
    {
	overwrite(kw, stdscr);
	clearok(curscr, TRUE);
	touchwin(cw);
	draw(cw);
	ky = y;
	kx = x;
    }
}
