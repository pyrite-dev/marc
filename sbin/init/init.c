#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <time.h>
#include <signal.h>
#include <unistd.h>
#include <ttyent.h>

#include <sys/wait.h>

#define GETTY_SPACING            5      /* N secs minimum getty spacing */
#define GETTY_SLEEP             30      /* sleep N secs after spacing problem */
#define WINDOW_WAIT              3      /* wait N secs after starting window */
#define STALL_TIMEOUT           30      /* wait N secs after warning */
#define DEATH_WATCH             10      /* wait N secs for procs to die */

typedef void* (*state_func_t) (void);
typedef state_func_t (*state_t) (void);

void handle(sig_t handler, ...);

void badsys (int);
void disaster (int);
void transition_handler (int);

state_func_t runcom(void);
state_func_t read_ttys(void);
state_func_t multi_user(void);

void transition (state_t);
state_t requested_transition = runcom;

void stall (char *, ...);
void warning (char *, ...);
void emergency (char *, ...);

int main(int argc, char** argv){
	time_t startup;

        if (getuid() != 0) {
                fprintf(stderr, "init: %s\n", strerror(EPERM));
                exit(1);
        }

        if (getpid() != 1) {
                fprintf(stderr, "init: already running\n");
                exit(1);
        }

	time(&startup);

	printf("%s", ctime(&startup));

        handle(badsys, SIGSYS, 0);
        handle(disaster, SIGABRT, SIGFPE, SIGILL, SIGSEGV, SIGBUS, SIGXCPU, SIGXFSZ, 0);
        handle(transition_handler, SIGHUP, SIGTERM, SIGTSTP, 0);

	transition(requested_transition);
}

void handle(sig_t handler, ...){
        int sig;
        struct sigaction sa;
        int mask_everything;
        va_list ap;
        va_start(ap, handler);

        sa.sa_handler = handler;
        sigfillset(&mask_everything);

        while (sig = va_arg(ap, int)) {
                sa.sa_mask = mask_everything;
                sa.sa_flags = 0;
                sigaction(sig, &sa, (struct sigaction *) 0);
        }
        va_end(ap);
}

void badsys(int sig){
        static int badcount = 0;

        if (badcount++ < 25) return;
        disaster(sig);
}

void disaster(int sig){
        emergency("fatal signal: %s", strsignal(sig));

        sleep(STALL_TIMEOUT);
        _exit(sig);             /* reboot */
}

void transition_handler(int sig) {
        switch (sig) {
        case SIGHUP:
                /* TODO: clean tty */
                break;
        case SIGTERM:
		/* TODO: shutdown */
                break;
        case SIGTSTP:
		/* TODO: reboot */
                break;
        default:
                requested_transition = NULL;
                break;
        }
}

state_func_t runcom(void){
	pid_t pid, wpid;
	int status;

	if((pid = vfork()) == 0){
		execl("/bin/sh", "/bin/sh", "/etc/rc", NULL);
		_exit(-1);
	}

	if(pid == -1){
		/* TODO */
	}

	do{
		if((wpid = waitpid(-1, &status, 0)) < 0){
			/* TODO */
		}

		if(pid == wpid && WIFSTOPPED(status)){
			kill(pid, SIGCONT);
			wpid = -1;
		}
	}while(pid != wpid);

	return (state_func_t)read_ttys;
}

char ** construct_argv(char *command) {
        int argc = 0;
        char **argv = (char **) malloc(((strlen(command) + 1) / 2 + 1) * sizeof (char *));
        static const char separators[] = " \t";

        if ((argv[argc++] = strtok(command, separators)) == 0) return 0;
        while (argv[argc++] = strtok((char *) 0, separators)) continue;
        return argv;
}

void start_tty(const char* name, const char* getty){
	pid_t pid;
	char* g;
	char** args;

	if((pid = fork()) < 0){
		/* TODO */
		return;
	}

	if(pid == 0) return;

	g = malloc(strlen(getty) + 1 + strlen(name) + 1);
	strcpy(g, getty);
	strcat(g, " ");
	strcat(g, name);

	args = construct_argv(g);

	execvp(args[0], args);
}

state_func_t read_ttys(void){
	struct ttyent* ent;

	setttyent();
	while((ent = getttyent()) != NULL){
		start_tty(ent->ty_name, ent->ty_getty);
	}
	endttyent();

	return (state_func_t)multi_user;
}

state_func_t multi_user(void){
	int status;

	requested_transition = NULL;

	printf("Entering multiuser\n");

	while(!requested_transition){
		wait(&status);
	}

	return (state_func_t)requested_transition;
}

void transition(state_t s) {
        for (;;) s = (state_t) (*s)();
}

/* TODO: use syslog */
void stall(char *message, ...) {
        va_list ap;

	va_start(ap, message);
	vfprintf(stderr, message, ap);
	va_end(ap);

	sleep(STALL_TIMEOUT);
}

/* TODO: use syslog */
void warning(char *message, ...) {
        va_list ap;

	va_start(ap, message);
	vfprintf(stderr, message, ap);
	va_end(ap);
}

/* TODO: use syslog */
void emergency(char *message, ...) {
        va_list ap;

	va_start(ap, message);
	vfprintf(stderr, message, ap);
	va_end(ap);
}
