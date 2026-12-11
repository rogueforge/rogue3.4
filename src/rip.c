/*
 * File for the fun ends
 * Death or a total win
 *
 * @(#)rip.c	X.XX (Berkeley) XX/XX/XX
 */

#include <curses.h>
#include <time.h>
#include <signal.h>
#include <ctype.h>
#include <string.h>
#include <sys/types.h>
#include <sys/time.h>
#include <sys/resource.h>
#include "mach_dep.h"
#include "rogue.h"

static char *rip[] = {
"                       __________",
"                      /          \\",
"                     /    REST    \\",
"                    /      IN      \\",
"                   /     PEACE      \\",
"                  /                  \\",
"                  |                  |",
"                  |                  |",
"                  |   killed by a    |",
"                  |                  |",
"                  |       1980       |",
"                 *|     *  *  *      | *",
"         ________)/\\\\_//(\\/(/\\)/\\//\\/|_)_______",
    0
};

char	*killname();

/*
 * death:
 *	Do something really fun when he dies
 */
death(monst)
register char monst;
{
    register char **dp = rip, *killer;
    register struct tm *lt;
    time_t date;
    char buf[80];
    struct tm *localtime();

    time(&date);
    lt = localtime(&date);
    clear();
    move(8, 0);
    while (*dp)
	printw("%s\n", *dp++);
    mvaddstr(14, 28-((strlen(whoami)+1)/2), whoami);
    purse -= purse/10;
    sprintf(buf, "%d Au", purse);
    mvaddstr(15, 28-((strlen(buf)+1)/2), buf);
    killer = killname(monst);
    mvaddstr(17, 28-((strlen(killer)+1)/2), killer);
    if (*killer == 'a' || *killer == 'e' || *killer == 'i' ||
	*killer == 'o' || *killer == 'u')
	    mvaddch(16, 33, 'n');
    sprintf(prbuf, "%4d", 1900 + lt->tm_year);
    mvaddstr(18, 26, prbuf);
    move(LINES-1, 0);
    draw(stdscr);
    score(purse, 0, monst);
    endwin();
    exit(0);
}

/*
 * score -- figure score and post it.
 */
/* VARARGS2 */
score(amount, flags, monst)
char monst;
{
    struct sc_ent {
	int sc_score;
	char sc_name[80];
	int sc_flags;
	int sc_level;
	char sc_monster;
    } top_ten[10];
    register int i, j, got, locked = FALSE;
    register FILE *outf;
    register char *killer, *why = NULL;
    struct rlimit lim;
    sigset_t set, oset, hold;
    bool norec;

    norec = !rg_result(amount, flags, monst);
    /*
     * Open file and read list
     */

    {
    static char *reason[] = {
	"killed",
	"quit",
	"A total winner",
    };
    if (fd < 0 || (outf = fdopen(fd, "w")) == NULL)
	return;

    memset((char *) top_ten, 0, sizeof top_ten);
    for (i = 0; i < 10; i++)
    {
	top_ten[i].sc_score = 0;
	for (j = 0; j < 80; j++)
	    top_ten[i].sc_name[j] = rnd(255);
	top_ten[i].sc_flags = RN;
	top_ten[i].sc_level = RN;
	top_ten[i].sc_monster = RN;
    }

    if (flags == -1)
	signal(SIGINT, SIG_DFL);
    else
    {				/* the score goes in before either ends it */
	signal(SIGINT, SIG_IGN);
	signal(SIGQUIT, SIG_IGN);
	sigemptyset(&hold);	/* and before a hangup or a terminate */
	sigaddset(&hold, SIGHUP);
	sigaddset(&hold, SIGTERM);
	sigprocmask(SIG_BLOCK, &hold, (sigset_t *) NULL);
    }
#ifdef SIGWINCH
    signal(SIGWINCH, SIG_IGN);
#endif
#ifdef SIGTSTP
    signal(SIGTSTP, SIG_DFL);
#endif
    if (!waswizard && !(locked = lock_score()))
	why = "was kept locked";
    got = encread((char *) top_ten, sizeof top_ten, fd);
    if (got < 0 && locked)
    {
	locked = FALSE;
	why = "could not be read";
    }
    for (i = j = 0; i < 10; i++)
	if ((int) ((i + 1) * sizeof top_ten[0]) <= got && top_ten[i].sc_score > 0
	    && top_ten[i].sc_flags >= 0 && top_ten[i].sc_flags <= 2)
		top_ten[j++] = top_ten[i];
    while (j < 10)
	top_ten[j++].sc_score = 0;
    /*
     * Insert her in list if need be
     */
    if (locked)
    {
	for (i = 0; i < 10; i++)
	    if (amount > top_ten[i].sc_score)
		break;
	if (i < 10)
	{
	    for (j = 9; j > i; j--)
		top_ten[j] = top_ten[j-1];
	    top_ten[i].sc_score = amount;
	    strcpy(top_ten[i].sc_name, whoami);
	    top_ten[i].sc_flags = flags;
	    if (flags == 2)
		top_ten[i].sc_level = max_level;
	    else
		top_ten[i].sc_level = level;
	    top_ten[i].sc_monster = monst;
	}
    }
    /*
     * Update the list file, and let go of it, before waiting for the
     * player, who may never come back
     */
    sigfillset(&set);
    sigprocmask(SIG_BLOCK, &set, &oset);
    if (locked
	&& !(getrlimit(RLIMIT_FSIZE, &lim) == 0 && lim.rlim_cur < sizeof top_ten))
    {
	fseek(outf, 0L, 0);
	encwrite((char *) top_ten, sizeof top_ten, outf);
    }
    fclose(outf);
    fd = -1;
    sigprocmask(SIG_SETMASK, &oset, (sigset_t *) NULL);
    if (flags != -1)
    {
	sigprocmask(SIG_UNBLOCK, &hold, (sigset_t *) NULL);
	signal(SIGINT, SIG_DFL);	/* the waits can be cut short again */
	signal(SIGQUIT, endit);
	/*
	 * Ask while the last screen is still up: a terminal that keeps
	 * the game on a screen of its own takes it away at endwin()
	 */
	if (!isendwin())
	{
#ifdef SIGTSTP
	    signal(SIGTSTP, SIG_IGN);	/* a stop would keep curses' modes */
#endif
	    mvaddstr(LINES-1, 0, "[Press return to continue]");
	    clrtoeol();
	    draw(stdscr);
	    wait_for('\n');
	    endwin();
#ifdef SIGTSTP
	    signal(SIGTSTP, SIG_DFL);
#endif
	}
	else
	{
	    printf("[Press return to continue]");
	    wait_for('\n');
	}
	if (norec)
	    printf("\nSorry, no record of this game could be written.\n");
    }
    /*
     * Print the list
     */
    if (why != NULL)
	printf("\nThe score file %s, and this score is not in it.\n", why);
    printf("\nTop Ten Adventurers:\nRank\tScore\tName\n");
    for (i = 0; i < 10; i++) {
	if (top_ten[i].sc_score
	    && top_ten[i].sc_flags >= 0 && top_ten[i].sc_flags <= 2) {
	    top_ten[i].sc_name[79] = '\0';
	    for (j = 0; top_ten[i].sc_name[j] != '\0'; j++)
		if (top_ten[i].sc_name[j] < ' ' || top_ten[i].sc_name[j] > '~')
		    top_ten[i].sc_name[j] = '?';
	    printf("%d\t%d\t%s: %s on level %d", i + 1,
		top_ten[i].sc_score, top_ten[i].sc_name, reason[top_ten[i].sc_flags],
		top_ten[i].sc_level);
	    if (top_ten[i].sc_flags == 0) {
		printf(" by a");
		killer = killname(top_ten[i].sc_monster);
		if (*killer == 'a' || *killer == 'e' || *killer == 'i' ||
		    *killer == 'o' || *killer == 'u')
			putchar('n');
		printf(" %s", killer);
	    }
	    printf(".\n");
	}
    }
    }
}

/*
 * lock_score:
 *	Lock the score file, waiting up to LOCKWAIT seconds for a game
 *	that has it locked, and return TRUE if it is locked now.  A game
 *	that is stopped keeps its lock for as long as it is stopped, and
 *	a lock cannot be taken from it.  The table is not written without
 *	the lock: score() leaves the score out, and says so.
 *
 *	lockf() gives the lock to the games that wait for it one at a
 *	time, in turn, and an alarm ends the wait.  Games that looked for
 *	the lock now and again would give up together and write over each
 *	other's scores.  The alarm goes off again every second after the
 *	first, in case that came before the wait had begun.
 */
#define LOCKWAIT	10

static void
lock_late(sig)
int sig;
{
}

lock_score()
{
    struct sigaction sa, osa;
    struct itimerval it;
    sigset_t set;
    int locked;

    sa.sa_handler = lock_late;		/* which does not start lockf() again */
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;
    sigaction(SIGALRM, &sa, &osa);
    sigemptyset(&set);			/* the game may have been started */
    sigaddset(&set, SIGALRM);		/* with the alarm held back */
    sigprocmask(SIG_UNBLOCK, &set, (sigset_t *) NULL);
    it.it_value.tv_sec = LOCKWAIT;
    it.it_interval.tv_sec = 1;
    it.it_value.tv_usec = it.it_interval.tv_usec = 0;
    setitimer(ITIMER_REAL, &it, (struct itimerval *) NULL);
    locked = lockf(fd, F_LOCK, 0L) == 0;
    it.it_value.tv_sec = it.it_interval.tv_sec = 0;
    setitimer(ITIMER_REAL, &it, (struct itimerval *) NULL);
    sigaction(SIGALRM, &osa, (struct sigaction *) NULL);
    return locked;
}

total_winner()
{
    register struct linked_list *item;
    register struct object *obj;
    register int worth;

    for (item = pack; item != NULL; item = next(item))
    {
	obj = (struct object *) ldata(item);
	switch (obj->o_type)
	{
	    when FOOD:
		purse += 2;
	    case WEAPON:
		switch (obj->o_which)
		{
		    when MACE: worth = 8;
		    when SWORD: worth = 15;
		    when BOW: worth = 75;
		    when ARROW: worth = 1;
		    when DAGGER: worth = 2;
		    when ROCK: worth = 1;
		    when TWOSWORD: worth = 30;
		    when SLING: worth = 1;
		    when DART: worth = 1;
		    when CROSSBOW: worth = 15;
		    when BOLT: worth = 1;
		    when SPEAR: worth = 2;
		    otherwise: worth = 0;
		}
		purse += worth * (1 + (10 * (obj->o_dplus + obj->o_hplus)));
	    when ARMOR:
		switch (obj->o_which)
		{
		    when LEATHER: worth = 5;
		    when RING_MAIL: worth = 30;
		    when STUDDED_LEATHER: worth = 15;
		    when SCALE_MAIL: worth = 3;
		    when CHAIN_MAIL: worth = 75;
		    when SPLINT_MAIL: worth = 80;
		    when BANDED_MAIL: worth = 90;
		    when PLATE_MAIL: worth = 400;
		    otherwise: worth = 0;
		}
		purse += worth * (1 + (10 * (a_class[obj->o_which] - obj->o_ac)));
	    when POTION:
	    case SCROLL:
		purse += rnd(100) + 50;
	    when AMULET:
		purse += 1000;
	}
    }
    wclear(cw);
    wmove(cw, LINES-1, 0);
    draw(cw);
    endwin();
    printf("Congratulations, you have made it to the light of day!\n");
    printf("You have joined the elite ranks of those who have escaped\n");
    printf("the Dungeons of Doom alive.  You journey home and sell all your\n");
    printf("loot at a great profit and are admitted to the fighters guild.\n");
    score(purse, 2, 0);
    exit(0);
}

char *
killname(monst)
register char monst;
{
    if (isupper((unsigned char) monst))
	return monsters[monst-'A'].m_name;
    else if (monst == 'a')
	return "arrow";
    else
	return "dart";
}
