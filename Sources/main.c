/* @(#)$Id: main.c,v 1.21 2000/04/25 00:04:27 seks Exp $ */

/* Undernet Channel Service (X)
 * Copyright (C) 1995-2002 Robin Thellend
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 59 Temple Place, Suite 330, Boston, MA  02111-1307  USA
 *
 * The author can be contact by email at <csfeedback@robin.pfft.net>
 *
 * Please note that this software is unsupported and mostly
 * obsolete. It was replaced by GNUworld/CMaster. See
 * http://gnuworld.sourceforge.net/ for more information.
 */

#define MAIN
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netdb.h>
#include <stdlib.h>
#include <ctype.h>
#include <signal.h>
#include <sys/stat.h>
#include <time.h>
#include <sys/time.h>
#include <sys/ioctl.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/resource.h>
#include <stdarg.h>
#include "../config.h"
#include "debug.h"
#include "defines.h"
#include "struct.h"
#include "lang.h"
#include "prototypes.h"
#include "events.h"
#include "flags.h"
#include "version.h"

#ifndef SIGCLD
#define SIGCLD SIGCHLD
#endif
#if !defined(__FreeBSD__)
extern int errno;
#endif
char conf[256] = "./cs.conf";
char mynick[NICK_LENGTH] = DEFAULT_NICKNAME;
char myuser[USERNAME_LENGTH] = DEFAULT_USERNAME;
char mysite[SITE_LENGTH] = DEFAULT_HOSTNAME;
char myrealname[REALNAME_LENGTH] = DEFAULT_REALNAME;
char myYYXXX[6];
char myYY[3];
char myuplinkYY[3] = "";
char myuplinkname[SERVER_NAME_LENGTH] = "";
#ifdef UWORLD
char uworldYY[3] = "";
#endif
char *TmpPtr;
int logfile;
int bursting = 0;
int burstCommands = 0;
time_t burstStartTime;
time_t now;
time_t logTS = 0;
time_t TSoffset = 0;
time_t TSonline;
time_t TSconnect;
unsigned long long TTLREADBYTES = 0;
unsigned long long TTLSENTBYTES = 0;
unsigned long TTLALLOCMEM = 0;
unsigned long long HTTPTTLSENTBYTES = 0;
long CurrentSendQ = 0;

char server[SERVER_NAME_LENGTH] = DEFAULT_SERVER;

unsigned int XQ_rejects = 0;

RegUser *UserList[1000];
ShitUser *ShitList[1000];
aluser *Lusers[1000];
achannel *ChannelList[1000];
adefchan *DefChanList = NULL;
anevent *EventList = NULL;
aserver *ServerList = NULL;
aserver VirtualServer;
dbquery *DBQuery = NULL;
dbsync *DBSync = NULL;
syncchan *SyncChan = NULL;
#ifdef DOHTTP
http_socket *HttpList = NULL;
http_file_pipe *FilePipes = NULL;
int dccUsers = 0;
#endif
misc_socket *MiscList = NULL;
irc_socket Irc =
{-1, 0, NULL, NULL, NULL};
unsigned long MEM_buffers = 0;

static int Data_files_loaded = 0;

int DB_Save_Status = -1;
char DB_Save_Nick[NICK_LENGTH] = "";

const unsigned int glob_cksum1 = BINCKSUM1;
const unsigned int glob_cksum2 = 0;

#ifdef FAKE_UWORLD
char ufakeYYXXX[6];
char ufakeYY[3];
int Uworld_status = 0;
time_t UworldTS, UworldServTS;
#endif

#ifdef NICKSERV
char nservYYXXX[6];
int NServ_status = 1;
#endif

#ifdef BACKUP
char backupYYXXX[6];
#endif

void rec_sigpipe(int sig)
{
  quit("ERROR: Received SIGPIPE :(", 1);
}

void rec_sigsegv(int sig)
{
  quit("ERROR: Received SIGSEGV :(", 1);
}

void rec_sigbus(int sig)
{
  quit("ERROR: Received SIGBUS :(", 1);
}

void rec_sigterm(int sig)
{
  quit("Oops! I'll be right back...", 0);
}

void rec_sigint(int sig)
{
  restart("Received SIGINT.. that probably meant "
    "\"restart you stupid bot!\" ;)");
}

void rec_sigusr(int sig)
{
  /*fflush(logfile); */
  signal(SIGUSR1, rec_sigusr);
}

void regist(void)
{
  char buffer[512];
  time_t t;
  t = time(NULL);

  /* First clean memory */
  // QuitAll(); 

  bursting = 1;
  burstStartTime = now;

  /* Setting numerics. */
  inttobase64(myYY, NUMERIC, 2);
  sprintf(myYYXXX, "%sAAA", myYY);

  /* Then send reg stuff to server.. */
  sprintf(buffer, "PASS :%s\nSERVER %s 1 %ld %ld J10 %s]]] +s :%s\n",
    PASSWORD, SERVERNAME, t, t, myYY, SERVERINFO);
  sendtoserv(buffer);
}

void signon(void)
{
  char buffer[512];
  sprintf(buffer, "%s N %s 1 31337 %s %s %s AAAAAA %s :%s\n", myYY, mynick, myuser, mysite, UMODE, myYYXXX, myrealname);
  sendtoserv(buffer);
#ifdef BACKUP
  /* see above */
  sprintf(backupYYXXX, "%sAAB", myYY);
  sprintf(buffer, "%s N %s 1 31337 %s %s %s AAAAAA %s :%s\n", myYY, MAIN_NICK, myuser, mysite, UMODE, backupYYXXX, MAIN_REALNAME);
  sendtoserv(buffer);
  sprintf(buffer, "%s A :^BTemporarily down.. please use %s^B\n", backupYYXXX, mynick);
  sendtoserv(buffer);
#endif
#ifdef FAKE_UWORLD
  if (Uworld_status == 1)
    IntroduceUworld();
#endif
#ifdef NICKSERV
  if (NServ_status == 1)
    IntroduceNickserv();
#endif
}

#ifdef FAKE_UWORLD
void IntroduceUworld(void)
{
  char buffer[512];
  UworldServTS = now;
  UworldTS = logTS;	/* force nick collision */

  inttobase64(ufakeYY, UFAKE_NUMERIC, 2);
  sprintf(ufakeYYXXX, "%sAAA", ufakeYY);

  sprintf(buffer, "%s S %s 2 0 %ld J10 %sAAA +s :%s\n"
    "%s N %s 2 31337 %s %s +iodkw AAAAAA %s :%s\n%s EB\n%s EA\n",
    myYY, UFAKE_SERVER, UworldServTS, ufakeYY, UFAKE_INFO,
    ufakeYY, UFAKE_NICK, UFAKE_NICK, UFAKE_HOST, ufakeYYXXX, UFAKE_INFO,
    ufakeYY, ufakeYY);
  sendtoserv(buffer);
}

void KillUworld(char *msg)
{
  char buffer[200];
  sprintf(buffer, "%s Q :%s\n"
    "%s SQ %s %ld :%s\n",
    ufakeYYXXX, msg,
    ufakeYY, SERVERNAME, UworldServTS, msg);
  sendtoserv(buffer);
}
#endif

#ifdef NICKSERV
void IntroduceNickserv(void)
{
  char buffer[512];

#ifdef BACKUP
  sprintf(nservYYXXX, "%sAAC", myYY);
#else
  sprintf(nservYYXXX, "%sAAB", myYY);
#endif
  sprintf(buffer, "%s N %s 1 31337 %s %s +kd AAAAAA %s :%s\n",
    myYY, NSERV_NICK, NSERV_USER, NSERV_HOST,
    nservYYXXX, NSERV_INFO);
  sendtoserv(buffer);
  NServ_status = 1;
}

void KillNickserv(char *msg)
{
  char buffer[200];
  sprintf(buffer, "%s Q :%s\r\n", nservYYXXX, msg);
  sendtoserv(buffer);
  NServ_status = 0;
}
#endif

int reconnect(char *server)
{
#ifdef BACKUP
  quit("DISCONNECTED", 0);
  /* not reached */
#else
  close(Irc.fd);
  Irc.fd = -1;
#ifdef DEBUG
  printf("Lost connection... sleeping 5 seconds...\n");
#endif
  PutLog("Lost connection somehow.. trying to reconnect in 5 seconds");
  sleep(5);
  QuitAll();
  if (!connection(server))
  {
    regist();
    return 0;
  }
  else
    return 1;
#endif
}

void try_later(char *server)
{
#ifdef BACKUP
  quit("DISCONNECTED", 0);
#else
  close(Irc.fd);
  QuitAll();
  do
  {
    Irc.fd = -1;
    PutLog("Oh well.. let's try again in one minute");
#ifdef DEBUG
    printf("Unable to keep the connection... sleeping 60 seconds...\n");
#endif
    sleep(60);
  }
  while (connection(server));
  regist();
#endif
}


void dumpcore(char *source)
{
  int file;
  pid_t pid;
  char global[] = "*";

  if (*source && Access(global, source) < LEVEL_CORE)
  {
    notice(source, "Sorry. Your Access is a little too low for that!");
    return;
  }

  pid = getpid();
  if (fork() >= 0)
  {
    kill(pid, SIGABRT);
  }

  /* rewrite the pid file after the fork()
   */
  alarm(2);
  file = open(PIDFILE, O_WRONLY | O_CREAT | O_TRUNC, 0600);
  alarm(0);
  if (file >= 0)
  {
    char buf[32];
    sprintf(buf, "%ld\n", (long)getpid());
    alarm(2);
    write(file, buf, strlen(buf));
    alarm(0);
    close(file);
  }

  PutLog("Core dumped");

  if (*source)
  {
    notice(source, "Core dumped");
  }
}

#ifdef RUSAGE_SELF
void show_rusage(char *source)
{
  char buffer[512], global[] = "*";
  struct rusage usage;

  if (Access(global, source) < RUSAGE_ACCESS)
  {
    notice(source, "This command is not for you!");
    return;
  }

  getrusage(RUSAGE_SELF, &usage);
  sprintf(buffer, "utime: %ld.%06lds stime: %ld.%06lds",
    (long)usage.ru_utime.tv_sec, (long)usage.ru_utime.tv_usec,
    (long)usage.ru_stime.tv_sec, (long)usage.ru_stime.tv_usec);
  notice(source, buffer);
  sprintf(buffer, "maxrss: %ld ixrss %ld idrss: %ld isrss: %ld",
    (long)usage.ru_maxrss, (long)usage.ru_ixrss, (long)usage.ru_isrss,
    (long)usage.ru_isrss);
  notice(source, buffer);
  sprintf(buffer, "minflt: %ld majflt: %ld nswap: %ld",
    (long)usage.ru_minflt, (long)usage.ru_majflt, (long)usage.ru_nswap);
  notice(source, buffer);
  sprintf(buffer, "inblock: %ld oublock: %ld msgsnd: %ld msgrcv: %ld",
    (long)usage.ru_inblock, (long)usage.ru_oublock, (long)usage.ru_msgsnd,
    (long)usage.ru_msgrcv);
  notice(source, buffer);
  sprintf(buffer, "nsignals: %ld nvcsw: %ld nivcsw: %ld",
    (long)usage.ru_nsignals, (long)usage.ru_nvcsw, (long)usage.ru_nivcsw);
  notice(source, buffer);
}
#endif

int quit(char *msg, int flag)
{
  char buffer[200];
#ifdef HISTORY
  History(NULL);
#endif

  if (Data_files_loaded)
  {
    /*SaveUserList("",NULL); */
    do_cold_sync();	/* save userlist */
    SaveShitList("", NULL);
    SaveDefs("");
#ifdef NICKSERV
    nserv_save();
#endif
    sync();
  }

  if (!msg || !*msg)
    sprintf(buffer, "%s SQ %s 0 :die request\n",
      myYY, SERVERNAME);
  else
    sprintf(buffer, "%s Q :%s\n"
      "%s SQ %s 0 :%s\n",
      myYYXXX, msg, myYY, SERVERNAME, msg);

  if (Irc.fd >= 0)
  {
    sendtoserv(buffer);
    dumpbuff();
  }

  sprintf(buffer, "LEAVING (%s)", msg);
  PutLog(buffer);
  PutLog("Closing log file");
  close(logfile);

#ifdef DEBUG_MALLOC
  close_debug_malloc();
#endif

#ifdef DOHTTP
  register http_socket *tmp;
  for (tmp = HttpList; tmp != NULL; tmp = tmp->next)
  {
    if (tmp->fd > 0)
      close(tmp->fd);
  }
#endif

  sleep(5);
  close(Irc.fd);

  unlink(PIDFILE);

  if (flag)
    abort();
  else
    exit(0);
}

int restart(char *msg)		/* added by Kev */
{
  char buffer[600] = "";
  int i;

  SaveUserList("", NULL);	/* save necessary data... */
  SaveShitList("", NULL);
  SaveDefs("");
#ifdef NICKSERV
  nserv_save();
#endif
  sync();

  if (!msg || !*msg)	/* send out QUIT/SQUIT stuff... */
    sprintf(buffer, "%s SQ %s 0 :restart request\n",
      myYY, SERVERNAME);
  else
    sprintf(buffer, "%s Q :%s\n"
      "%s SQ %s 0 :%s\n",
      myYYXXX, msg, myYY, SERVERNAME, msg);

  if (Irc.fd >= 0)
  {	/* clear buffer... */
    sendtoserv(buffer);
    dumpbuff();
  }

  sprintf(buffer, "RESTARTING (%s)", msg);	/* log the restart... */
  PutLog(buffer);
  sleep(5);
  switch (fork())
  {
  case -1:
    PutLog("Fork error; unable to restart");	/* couldn't fork :/ */
    PutLog("Closing log file");	/* and close the log file... */
    close(logfile);
    break;

  case 0:
    /* No need to write "closing log file". It's already done by parent */
    close(logfile);	/* redundant, I know, but I want to know why it didn't
			   come back.... */
    for (i = 0; i < MAX_CONNECTIONS; i++)
      close(i);		/* close all fds -seks */
    sprintf(buffer, "%s/%s", HOMEDIR, EXEC_FILE);
    execl(buffer, EXEC_FILE, (char *)NULL);	/* and restart */
    break;

  default:
    PutLog("Closing log file");
    close(logfile);
    exit(0);
  }
  exit(-1);
}

void notice(char *target, char *msg)
{
  char buffer[1024] = "";

#if defined(DOHTTP) && !defined(HTTP_EXT_DISABLE)
  if (*target == '_') // TODO: Proper tracking of Virtual Server connections.
  {
    chat_notice(target, msg);
    return;
  }
#endif

  sprintf(buffer, "%s O %s :%s\n", myYYXXX, target, msg);
  sendtoserv(buffer);
}

void servnotice(char *target, char *msg)
{
  char buffer[1024];
  sprintf(buffer, "%s O %s :%s\n", myYY, target, msg);
  sendtoserv(buffer);
}


void broadcast(char *msg, int evenwallop)
{
  char buffer[1024] = "";
  achannel *chan;

  chan = ToChannel(BROADCAST_CHANNEL);
  if (chan != NULL)
  {
    sprintf(buffer, "[%s] %s", mynick, msg);
    servnotice(BROADCAST_CHANNEL, buffer);
  }
  else if (evenwallop)
  {
    sprintf(buffer, "%s WA :%s\n",
      myYY, msg);
    sendtoserv(buffer);
  }
#if defined(DOHTTP) && !defined(HTTP_EXT_DISABLE)
  sprintf(buffer, "[%s] %s", mynick, msg);
  chat_sendtoall(NULL, buffer);
#endif
}

char *ToWord(int nb, char *string)
{
  register char *ptr1 = string;
  register char *ptr2;
  register int i = 0;
  while (i != nb)
  {
    if ((ptr2 = strchr(ptr1, ' ')) != NULL)
    {
      while (*(++ptr2) == ' ');
      ptr1 = ptr2;
    }
    else
      ptr1 = strchr(ptr1, '\0');
    i++;
  }
  return ptr1;
}

void GetWord(int nb, char *string, char *output)
{
  register char *ptr1;
  register char *ptr2;
  register int count = 0;

  ptr1 = ToWord(nb, string);
  ptr2 = output;
  while (*ptr1 && *ptr1 != ' ' && count++ < 75)
    *(ptr2++) = *(ptr1++);
  *ptr2 = 0;
}

void GetnWord(int nb, char *string, char *output, int n)
{
  register char *ptr1;
  register char *ptr2;
  register int count = 0;

  ptr1 = ToWord(nb, string);
  ptr2 = output;
  while (*ptr1 && *ptr1 != ' ' && count++ < n)
    *(ptr2++) = *(ptr1++);
  *ptr2 = 0;
}

int StringSize(const char *sentence)
{
    int counted = 0;

    int inword = 0;

    do switch(*sentence) {
        case '\0':
        case ' ': case '\t': case '\n': case '\r':
            if (inword) { inword = 0; counted++; }
            break;
        default: inword = 1;
    } while(*sentence++);

    return counted;
}

char *randstring(int length)
{
    char *string = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    size_t stringLen = 26*2+10;
    char *randomString;

    srand(time(NULL));

    randomString = malloc(sizeof(char) * (length + 1));

    if (!randomString)
        return (char*)0;

    unsigned int key = 0;

    for (int n = 0;n < length;n++)
    {
        key = rand() % stringLen;
        randomString[n] = string[key];
    }

    randomString[length] = '\0';

    return randomString;
}

char *time_remaining(time_t t)
{
  static char s[80];
  int days, hours, mins, secs;

  days = (int)t / 86400;
  t %= 86400;
  hours = (int)t / 3600;
  t %= 3600;
  mins = (int)t / 60;
  t %= 60;
  secs = (int)t;

  if (days == 0)
    sprintf(s, "%02d:%02d:%02d", hours, mins, secs);
  else if (days == 1)
    sprintf(s, "1 day, %02d:%02d:%02d", hours, mins, secs);
  else
    sprintf(s, "%d days, %02d:%02d:%02d", days, hours, mins, secs);

  return s;
}

// Credit: Srvx
void pong(char *who, char *remotets)
{
  char buffer[256] = "";
  char *delim;
  struct timeval orig;
  struct timeval sys_now;
  int diff = 0;

  orig.tv_sec = strtoul(remotets + 1, &delim, 10);
  orig.tv_usec = (*delim == '.') ? strtoul(delim + 1, NULL, 10) : 0;
  gettimeofday(&sys_now, NULL);
  diff = (sys_now.tv_sec - orig.tv_sec) * 1000 + (sys_now.tv_usec - orig.tv_usec) / 1000;

  sprintf(buffer, "%s Z %s %s %d %lu.%06lu\n", myYY, who, remotets, diff, (unsigned long)sys_now.tv_sec, (unsigned long)sys_now.tv_usec);
  sendtoserv(buffer);
}

void rpong(char *who, char *args)
{
  char buffer[80] = "";
  register aserver *server;
  server = ToServer(who);

  sprintf(buffer, "%s RO %s %s\n", myYY, server->name, args);
  sendtoserv(buffer);
}

/* Write one line to the log, stamped with the date. The text is logged as
 * is: it is never used as a format string, so it may contain user input. */
void PutLog(char *text)
{
  static char date[80];
  char finalMessage[2048];

  strcpy(date, ctime(&now));
  *strchr(date, '\n') = '\0';

  snprintf(finalMessage, sizeof(finalMessage), "%s: %s\n", date, text);

#ifdef DEBUG
  // Print to the console
  printf("%s", finalMessage);
#endif

  alarm(3);
  write(logfile, finalMessage, strlen(finalMessage));
  alarm(0);
}

/* printf-style PutLog(). The format must be a string literal. */
void PutLogf(const char *format, ...)
{
  char buffer[1024];
  va_list args;

  va_start(args, format);
  vsnprintf(buffer, sizeof(buffer), format, args);
  va_end(args);

  PutLog(buffer);
}

void checkpid(void)
{
  int file;
  pid_t pid = 0;
  char fmt[5] = "";

  if (sizeof(pid_t) == sizeof(long))
     strcpy(fmt, "%ld");
  else
    strcpy(fmt, "%d");

  alarm(2);
  file = open(PIDFILE, O_RDONLY);
  alarm(0);
  if (file >= 0)
  {
    char buf[32] = "";
    alarm(2);
    if (read(file, buf, 31) >= 0)
    {
      alarm(0);
      sscanf(buf, fmt, &pid);
    }
    else
    {
      alarm(0);
      pid = 0;
    }
    close(file);
  }

  if (pid == 0 || kill(pid, 0) != 0)
  {
    char buf[31] = "";
    alarm(2);
    file = open(PIDFILE, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    alarm(0);
    if (file < 0)
    {
      perror(PIDFILE);
      exit(1);
    }
    sprintf(buf, fmt, getpid());
    strcat(buf, "\n");
    alarm(2);
    if (write(file, buf, strlen(buf)) < 0)
    {
      fprintf(stderr, "%s: %s\n", PIDFILE, strerror(errno));
      exit(1);
    }
    alarm(0);

    if (close(file) < 0)
    {
      fprintf(stderr, "%s: %s\n", PIDFILE, strerror(errno));
      exit(1);
    }
  }
  else
  {
    /* the service is already running
     */
    exit(0);
  }
}

void proc(char *source, char *function, char *target, char *body)
{
  char buffer[512] = "";

  if (bursting) burstCommands++;

  if (strcmp(source, "SERVER") == 0 || strcmp(function, "S") == 0)
  {
    onserver(source, function, target, body);

  }
  else if (strcmp(function, "G") == 0)
  {
    pong(source, target);

  }
  else if (strcmp(function, "RI") == 0)
  {
    rpong(source, body);

  }
  else if (strcmp(function, "EB") == 0)
  {
    /* Ignore if it is not my uplink. */
    if (strcmp(source, myuplinkYY) != 0) return;

    signon();
    SendBurst();

    sprintf(buffer, "%s EA\n", myYY);
    sendtoserv(buffer);

#ifdef DEBUG
    printf("**************** BURSTING COMPLETED ****************\n");
    printf("\tReceived bytes:\t\t%lld\n", TTLREADBYTES);
    printf("\tSent bytes:\t\t%lld\n", TTLSENTBYTES);
    printf("\tBurst time:\t\t%ld seconds\n", now - burstStartTime);
    printf("\tProcessed commands:\t%d\n", burstCommands);
    printf("****************************************************\n");
#endif

    sprintf(buffer, "Completed ned burst in %ld seconds, read %lld bytes and processed %d commands",
      now - burstStartTime, TTLREADBYTES, burstCommands);
    PutLog(buffer);

    bursting = 0;
  }
  else if (strcmp(source, "ERROR") == 0 || strcmp(function, "Y") == 0)
  {
    PutLog(function);
    PutLog(target);
    PutLog(body);
    if (reconnect(server))
    {
      try_later(server);
      return;
    };

  }
  else if (strcmp(function, "SQ") == 0)
  {
    sprintf(buffer, "Received SQUIT from %s", GetNick(source));

    onsquit(source, target, body);
    if (ServerList == NULL)
    {
      PutLog(buffer);
#ifdef DEBUG
      puts(buffer);
#endif
#ifdef RECONNECT
      if (reconnect(server))
      {
	      try_later(server);
	      return;
      }
#else
      PutLog("Shutting down...");
      exit(0);
#endif
    }
  }
  else if (strcmp(function, "P") == 0)
  {
    privmsg(source, target, body);

  }
  else if (strcmp(function, "O") == 0)
  {	/* only for flood pro */
    onnotice(source, target, body);

  }
  else if (strcmp(function, "J") == 0 || strcmp(function, "C") == 0)
  {
    onjoin(function, source, target, body);

  }
  else if (strcmp(function, "B") == 0)
  {
    onburst(source, target, body);

  }
  else if (strcmp(function, "I") == 0)
  {
    oninvite(source, body);

  }
  else if (strcmp(function, "L") == 0)
  {
    onpart(source, target);

  }
  else if (strcmp(function, "D") == 0)
  {
    onkill(source, target, body);

  }
  else if (strcmp(function, "Q") == 0)
  {
    onquit(source);

  }
  else if (strcmp(function, "K") == 0)
  {
    onkick(source, target, body);

  }
  else if (strcmp(function, "M") == 0)
  {
    ModeChange(source, target, body);

  }
  else if (strcmp(function, "CM") == 0)
  {
    onclearmode(source, target, body);

  }
  else if (strcmp(function, "N") == 0)
  {
    onnick(source, target, body);

  }
  else if (strcmp(function, "AC") == 0)
  {
    onaccount(source, target, body);

  }
  else if (strcmp(function, "T") == 0)
  {
    ontopic(source, target, body);

  }
  else if (strcmp(function, "W") == 0)
  {
    onwhois(source, body + 1);

  }
  else if (strcmp(function, "SE") == 0)
  {
    onsettime(source, target);

  }
  else if (strcmp(function, "V") == 0)
  {
    showversion(source);

  }
  else if (strcmp(function, "XQ") == 0)
  {
    onxquery(source, target, body);

  }
}

/*
 * Speacial Undernet feature.
 * This command allows registration,
 * purging and parting through XQuery from X. Syntax:
 * <source> XQ <target> <routing> :REG <#channel> <YYXXX>
 * <source> XQ <target> <routing> :PURGE <#channel> <YYXXX>
 * <source> XQ <target> <routing> :PART <#channel> <YYXXX>
 * <source> XQ <target> <routing> :JOIN <#channel> <YYXXX>
 *
 * The response is the command followed by either YES or NO,
 * and the string of arguments.
 *
 * cmdptr: pointer to the command
 * bptr: pointer to the string of arguments received.
 * cptr: pointer to the channel name
 */
void
onxquery(char *source, char *target, char *body)
{
  // TODO: Add check for exact server name (we want this to come from channels.*)
  if (strlen(source) > 2 || strcmp(target, myYY) != 0)
    return;

  char channel[80] = "";
  char YYXXX[10] = "";
  char routing[30] = "";
  char cmd[40] = "";
  char *cptr, *bptr, *cmdptr;
  char buffer[BUFFER_BLOCK_SIZE];
  aluser* luser;

  GetWord(0, body, routing);
  GetWord(1, body, cmd);
  GetWord(2, body, channel);
  bptr = ToWord(2, body);
  cmdptr = cmd;
  cptr = channel;

  if (cmdptr[0] == ':') cmdptr++;

  GetnWord(3, body, YYXXX, 6);

  if (strcmp(cmdptr, "REG") != 0 && strcmp(cmdptr, "PURGE") != 0 && strcmp(cmdptr, "PART") != 0 && strcmp(cmdptr, "JOIN") != 0) {
    return;
  }

  if (cptr[0] != '#' || strlen(cptr) > 45)
  {
    sprintf(buffer, "onxquery(): Received invalid channel name: %s", cptr);
    PutLog(buffer);
    sprintf(buffer, "%s XR %s %s :%s NO %s\n", myYY, source, routing, cmdptr, bptr);
    sendtoserv(buffer);
    XQ_rejects++;
    return;
  }

  luser = ToLuser(YYXXX);
  if (luser == NULL)
  {
    PutLog("onxquery(): Cannot find user!");
    sprintf(buffer, "%s XR %s %s :%s NO %s\n", myYY, source, routing, cmdptr, bptr);
    sendtoserv(buffer);
    XQ_rejects++;
    return;
  }

  if (strcmp(cmdptr, "REG") == 0)
  {
    char mask[80] = "";
    char *passwd;

    time_t now1 = now + 3600;
    struct tm *tms = gmtime(&now1);

    /* Checking if the channel is already registered */
    int bad = 0;
    struct stat st;
    RegUser *reg;

    /* The channel is registered to the user's account, so the user must
     * be logged in. The numeric may belong to someone else by now. */
    if (!(luser->mode & LFL_REGISTERED) || luser->account == NULL)
    {
      sprintf(buffer, "onxquery(): REG for %s from %s, who is not logged in", cptr, luser->nick);
      PutLog(buffer);
      sprintf(buffer, "%s XR %s %s :REG NO %s\n", myYY, source, routing, bptr);
      sendtoserv(buffer);
      XQ_rejects++;
      return;
    }

    if (stat(make_dbfname(cptr), &st) >= 0)
      bad = 1;

    if (!bad)
    {
      reg = UserList[ul_hash(cptr)];
      while (reg != NULL && (strcasecmp(reg->channel, cptr) || reg->access == 0))
        reg = reg->next;
      if (reg != NULL)
        bad = 1;
    }

    if (bad)
    {
      sprintf(buffer, "onxquery(): Channel is already registered: %s", cptr);
      PutLog(buffer);
      sprintf(buffer, "%s XR %s %s :REG NO %s\n", myYY, source, routing, bptr);
      sendtoserv(buffer);
      XQ_rejects++;
      return;
    }

    // Register!
    passwd = randstring(10);
    sprintf(mask, "*!*@%s%s", luser->account, HIDDEN_HOST_SUFFIX);

    reg = (RegUser *) malloc(sizeof(RegUser));
    memset(reg, 0, sizeof(RegUser));
    reg->realname = (char *)malloc(strlen(luser->account) + 1);
    strcpy(reg->realname, luser->account);
    reg->match = (char *)malloc(strlen(mask) + 1);
    strcpy(reg->match, mask);

    sprintf(buffer, "%04d%02d%02d@%03ld (%s) %s!%s@%s",
      tms->tm_year + 1900, tms->tm_mon + 1, tms->tm_mday,
      1000 * (now1 % 86400) / 86400, luser->account,
      luser->nick, luser->username, gethost(luser));

    reg->modif = (char *)malloc(strlen(buffer) + 1);
    strcpy(reg->modif, buffer);

    reg->channel = (char *)malloc(strlen(cptr) + 1);
    strcpy(reg->channel, cptr);
    reg->passwd = (char *)malloc(strlen(passwd) + 1);
    strcpy(reg->passwd, passwd);
    reg->access = 500;
    reg->suspend = 0;
    reg->lastseen = now;
    reg->flags = 0;
    reg->offset = (off_t) - 1;
    reg->modified = 1;
    reg->next = UserList[ul_hash(cptr)];
    UserList[ul_hash(cptr)] = reg;
    cold_save_one(reg);

    sprintf(buffer, "X-REG: %s is registered to %s (%s)",
      reg->channel, reg->realname, reg->match);
    broadcast(buffer, 0);
    SpecLog(buffer);

#ifdef ALLOW_PAL
    join("", cptr, "");
    AddChan("", cptr, "");
#endif

    sprintf(buffer, "%s XR %s %s :REG YES %s %s\n", myYY, source, routing, bptr, passwd);
    sendtoserv(buffer);
    free(passwd);
  }
  else if (strcmp(cmdptr, "PURGE") == 0)
  {
    register ShitUser **shit, *tshit;
    register RegUser *user;
    register achannel *chan;
    register int index;

    if (!IsReg(cptr))
    {
      sprintf(buffer, "onxquery(): Receive purge for non-registered channel: %s", cptr);
      PutLog(buffer);
      sprintf(buffer, "%s XR %s %s :PURGE NO %s\n", myYY, source, routing, bptr);
      sendtoserv(buffer);
      XQ_rejects++;
      return;
    }

    chan = ToChannel(cptr);

    RemChan("", cptr, ""); // TODO: Only if defchan. 

    if (chan && chan->on)
      part("", cptr, "");

    shit = &ShitList[sl_hash(cptr)];
    while (*shit != NULL)
    {
      if (!strcasecmp((*shit)->channel, cptr))
      {
        tshit = *shit;
        *shit = (*shit)->next;
        TTLALLOCMEM -= strlen(tshit->match) + 1;
        free(tshit->match);
        TTLALLOCMEM -= strlen(tshit->from) + 1;
        free(tshit->from);
        TTLALLOCMEM -= strlen(tshit->reason) + 1;
        free(tshit->reason);
        TTLALLOCMEM -= strlen(tshit->channel) + 1;
        free(tshit->channel);
        TTLALLOCMEM -= sizeof(ShitUser);
        free(tshit);
      }
      else
        shit = &(*shit)->next;
    }

    index = ul_hash(cptr);
    user = UserList[index];
    while (user != NULL)
    {
      if (!strcasecmp(cptr, user->channel))
      {
        user->access = 0;
        user->flags = 0;
        user->modified = 0;	/* see the unlink() below */
        TTLALLOCMEM -= strlen(user->realname) + 1;
        free(user->realname);
        user->realname = (char *)malloc(6);
        strcpy(user->realname, "!DEL!");
        TTLALLOCMEM -= strlen(user->match) + 1;
        free(user->match);
        user->match = (char *)malloc(6);
        strcpy(user->match, "!DEL!");
      }
      user = user->next;
    }

    unlink(make_dbfname(cptr));

    sprintf(buffer, "%s XR %s %s :PURGE YES %s\n", myYY, source, routing, bptr);
    sendtoserv(buffer);
    sprintf(buffer, "X-PURGE: %s on the request of %s (%s)", cptr, luser->nick, luser->account);
    SpecLog(buffer);
    broadcast(buffer, 0);
  }
  else if (strcmp(cmdptr, "PART") == 0)
  {
    register achannel *ch;

    ch = ToChannel(cptr);
    if (ch == NULL)
    {
      sprintf(buffer, "onxquery(): Received part for non-existing channel: %s", cptr);
      PutLog(buffer);
      sprintf(buffer, "%s XR %s %s :PART NO %s\n", myYY, source, routing, bptr);
      sendtoserv(buffer);
      XQ_rejects++;
      return;
    }

    ch->on = 0;
    ch->AmChanOp = 0;
    if (ch->users == NULL)
      DelChannel(cptr);

    sprintf(buffer, "X-PART: %s on the request of %s (%s)", cptr, luser->nick, luser->account);
    PutLog(buffer);
    broadcast(buffer, 0);

    sprintf(buffer, "%s L %s :On the request of %s (%s)\n", myYYXXX, cptr, luser->nick, luser->account);
    sendtoserv(buffer);
    sprintf(buffer, "%s XR %s %s :PART YES %s\n", myYY, source, routing, bptr);
    sendtoserv(buffer);
  }
  else if (strcmp(cmdptr, "JOIN") == 0)
  {
    register achannel *ch;

    if (!IsReg(cptr))
    {
      sprintf(buffer, "onxquery(): Received JOIN for non-registered channel: %s", cptr);
      PutLog(buffer);
      sprintf(buffer, "%s XR %s %s :JOIN NO %s\n", myYY, source, routing, bptr);
      sendtoserv(buffer);
      XQ_rejects++;
      return;
    }

    sprintf(buffer, "X-JOIN: %s on the request of %s (%s)", cptr, luser->nick, luser->account);
    PutLog(buffer);
    broadcast(buffer, 0);

    ch = ToChannel(cptr);
    if (ch == NULL)
    {
      sprintf(buffer, "%s C %s %ld\n", myYYXXX, cptr, now + TSoffset);
      sendtoserv(buffer);
      NewChannel(cptr, now, 1);
    }
    else
    {
      sprintf(buffer, "%s J %s %ld\n", myYYXXX, cptr, ch->TS);
      sendtoserv(buffer);
      ch->on = 1;
      ch->lastact = now;
      if (IsOpless(channel) || ((ch->flags & CFL_ALWAYSOP) &&
        !ch->AmChanOp))
        AddEvent(EVENT_GETOPS,
          now + GETOPS_ONJOIN_DELAY, cptr);
    }

    sprintf(buffer, "%s XR %s %s :JOIN YES %s\n", myYY, source, routing, bptr);
    sendtoserv(buffer);
  }
}

int main(int argc, char **argv)
{
  extern void cksum(char *, unsigned int *, unsigned int *);
  extern void read_conf(char *);
  int i;
  unsigned int sum1, sum2;
#if !defined(DEBUG)
  int pid;
#ifdef TIOCNOTTY
  int fd;
#endif
#endif
#ifdef RLIMIT_CORE
  struct rlimit rlim;
#endif
//  char conf[256] = "./cs.conf";

  cksum(argv[0], &sum1, &sum2);

  if (argc == 3 && strcmp(argv[1], "-f") == 0)
  {
    strncpy(conf, argv[2], 255);
    conf[255] = '\0';
  }
  else if (argc != 1)
  {
    fprintf(stderr, "usage: %s [-f config_file]\n", argv[0]);
    exit(1);
  }

  read_conf(conf);

  if (chdir(HOMEDIR) < 0)
  {
    perror(HOMEDIR);
    exit(1);
  }

  umask(UMASK);

  now = time(NULL);

  signal(SIGSEGV, rec_sigsegv);
  signal(SIGBUS, rec_sigbus);
  signal(SIGTERM, rec_sigterm);
#ifndef DEBUG
  signal(SIGINT, rec_sigint);
#endif
  signal(SIGCLD, SIG_IGN);
  /*signal(SIGPIPE,rec_sigpipe); */
  signal(SIGPIPE, SIG_IGN);
  signal(SIGUSR1, rec_sigusr);
  signal(SIGALRM, SIG_IGN);
  signal(SIGURG, SIG_IGN);

  /* Make sure RLIMITs are set properly */
#ifdef RLIMIT_CORE
  if (!getrlimit(RLIMIT_CORE, &rlim))
  {
    rlim.rlim_cur = rlim.rlim_max;
    setrlimit(RLIMIT_CORE, &rlim);
  }
#endif
#ifdef RLIMIT_RSS
  if (!getrlimit(RLIMIT_RSS, &rlim))
  {
    rlim.rlim_cur = rlim.rlim_max;
    setrlimit(RLIMIT_RSS, &rlim);
  }
#elif defined(RLIMIT_VMEM)
  if (!getrlimit(RLIMIT_VMEM, &rlim))
  {
    rlim.rlim_cur = rlim.rlim_max;
    setrlimit(RLIMIT_VMEM, &rlim);
  }
#endif

#if !defined(DEBUG)
  /* if the service is not running in DEBUG mode, then
     it'll go in the background                         */

  switch (pid = fork())
  {
  case 0:
    /* this is the child part */
    /* close open streams */
    fclose(stdin);
    fclose(stdout);
    fclose(stderr);
#if defined(BSD) || defined(__FreeBSD__)
    setpgrp(0, getpid());
#else
    setpgrp();
#endif
#ifdef TIOCNOTTY
    if ((fd = open("/dev/tty", O_RDWR)) >= 0)
    {
      ioctl(fd, TIOCNOTTY, NULL);
      close(fd);
    }
#endif
    break;
  case -1:
    fprintf(stderr,
      "\n"
      "ERROR: not enough memory to fork()\n"
      "exiting...\n");
    exit(1);
  default:
    /* fork() succeeded.. no problem */
    exit(0);
  }
#endif

  /* Check if the service is already running. This MUST be
   * after any possible fork() because the pid is saved to
   * a file for further reference.
   */
  checkpid();

#ifndef DEBUG
  printf("%s is now running in the background [pid %ld]\n",
    mynick, (long)getpid());
#endif

  if ((logfile = open(LOGFILE, O_WRONLY | O_CREAT | O_APPEND, 0600)) < 0)
  {
    perror("LOGFILE");
    exit(1);
  }

  PutLog("Opening log file");

#ifdef DEBUG_MALLOC
  open_debug_malloc();
#endif

#ifdef DOHTTP
  open_http();
  read_http_conf("");
#endif

  InitEvent();

  /* init userlist & shitlist */
  for (i = 0; i < 1000; i++)
  {
    UserList[i] = NULL;
    ShitList[i] = NULL;
  }
  for (i = 0; i < 1000; i++)
  {
    Lusers[i] = NULL;
    ChannelList[i] = NULL;
  }

  memset(&VirtualServer, 0, sizeof(aserver));
  VirtualServer.name = (char *)malloc(15);
  strcpy(VirtualServer.name, "virtual.server");
  strcpy(VirtualServer.YY, "__");

  LoadUserList("");
  LoadShitList("");
  LoadDefs("");
#ifdef NICKSERV
  nserv_load();
#endif

  Data_files_loaded = 1;

  /* exit if connection failed on first attempt */
  if (connection(server))
    exit(1);

  /* OK.. connection succeeded now send signon stuff... */
  regist();

  TSonline = now;

  for (;;)
  {
    if (Irc.fd < 0 || wait_msg() < 0)
    {
      /* lost connection */
      try_later(server);
      continue;
    }
  }

  return 0;
}
