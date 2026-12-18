// LD_PRELOAD shim for the question "what ends the game's process": logs every exit(), _exit(), _Exit(), abort()
// and every fatal signal sent with kill()/tgkill()/pthread_kill() by any process of the launch (the game, wineserver,
// the launcher), with the caller's return address and the library it lies in. One file a process under
// $OBVR_EXIT_TRACE (a directory); nothing is done without it. What it cannot see: a SIGKILL from outside the launch
// and an exit by a raw syscall - a process that ends with no line here ended one of those two ways. A SIGTERM a
// process receives is logged with its sender (pid, name, command line) before it takes effect.
//
// Build: tools/exit-trace/build.sh   Use: --env OBVR_EXIT_TRACE=<dir> --env LD_PRELOAD=<lib64>:<lib32>
#define _GNU_SOURCE
#include <dlfcn.h>
#include <fcntl.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static void line(const char* format, ...) {
	const char* dir = getenv("OBVR_EXIT_TRACE");
	if (dir == NULL || dir[0] == 0) {
		return;
	}
	char comm[32] = "?";
	int c = open("/proc/self/comm", O_RDONLY);
	if (c >= 0) {
		ssize_t n = read(c, comm, sizeof(comm) - 1);
		close(c);
		if (n > 0) {
			comm[n - (comm[n - 1] == '\n')] = 0;
		}
	}
	char path[512];
	snprintf(path, sizeof(path), "%s/%d.log", dir, (int)getpid());
	int fd = open(path, O_WRONLY | O_CREAT | O_APPEND, 0644);
	if (fd < 0) {
		return;
	}
	struct timespec now;
	clock_gettime(CLOCK_REALTIME, &now);
	char text[1024];
	int used = snprintf(text, sizeof(text), "%ld.%03ld pid %d tid %ld %s: ", (long)now.tv_sec, now.tv_nsec / 1000000, (int)getpid(),
	                    (long)syscall(SYS_gettid), comm);
	va_list args;
	va_start(args, format);
	used += vsnprintf(text + used, sizeof(text) - used, format, args);
	va_end(args);
	if (used > (int)sizeof(text) - 2) {
		used = sizeof(text) - 2;
	}
	text[used++] = '\n';
	(void)!write(fd, text, used);
	close(fd);
}

static void from(const char* what, long value, void* caller) {
	Dl_info info;
	memset(&info, 0, sizeof(info));
	if (dladdr(caller, &info) != 0 && info.dli_fname != NULL) {
		line("%s(%ld) called from %p = %s+0x%lx (%s)", what, value, caller, info.dli_fname,
		     (unsigned long)((char*)caller - (char*)info.dli_fbase), info.dli_sname != NULL ? info.dli_sname : "?");
	} else {
		line("%s(%ld) called from %p (no library: PE code or a mapping)", what, value, caller);
	}
}

void exit(int status) {
	from("exit", status, __builtin_return_address(0));
	void (*next)(int) = (void (*)(int))dlsym(RTLD_NEXT, "exit");
	next(status);
	__builtin_unreachable();
}

void _exit(int status) {
	from("_exit", status, __builtin_return_address(0));
	syscall(SYS_exit_group, status);
	__builtin_unreachable();
}

void _Exit(int status) {
	from("_Exit", status, __builtin_return_address(0));
	syscall(SYS_exit_group, status);
	__builtin_unreachable();
}

void abort(void) {
	from("abort", 0, __builtin_return_address(0));
	void (*next)(void) = (void (*)(void))dlsym(RTLD_NEXT, "abort");
	next();
	__builtin_unreachable();
}

static int fatal(int sig) {
	return sig == SIGKILL || sig == SIGTERM || sig == SIGQUIT || sig == SIGABRT || sig == SIGINT || sig == SIGHUP || sig == SIGBUS ||
	       sig == SIGILL || sig == SIGFPE;
}

int kill(pid_t pid, int sig) {
	if (fatal(sig)) {
		from("kill to pid", (long)pid * 100 + sig, __builtin_return_address(0));
	}
	return (int)syscall(SYS_kill, pid, sig);
}

// SIGTERM: who sent it. The kernel hands the receiver the sender's pid (0 when the sender is in another pid
// namespace); its name and command line are read while it still lives. Then the default action, so the process
// ends as it would have.
static void read_proc(pid_t pid, const char* name, char* out, size_t size) {
	char path[64];
	snprintf(path, sizeof(path), "/proc/%d/%s", (int)pid, name);
	out[0] = 0;
	int fd = open(path, O_RDONLY);
	if (fd < 0) {
		return;
	}
	ssize_t n = read(fd, out, size - 1);
	close(fd);
	if (n <= 0) {
		return;
	}
	for (ssize_t i = 0; i < n - 1; ++i) {
		if (out[i] == 0 || out[i] == '\n') {
			out[i] = ' ';
		}
	}
	out[n - (out[n - 1] == '\n' || out[n - 1] == 0)] = 0;
}

static void on_term(int sig, siginfo_t* info, void* context) {
	(void)context;
	char comm[64], command[600];
	read_proc(info->si_pid, "comm", comm, sizeof(comm));
	read_proc(info->si_pid, "cmdline", command, sizeof(command));
	line("SIGNAL %d received: si_code %d, sender pid %d uid %d, sender's name \"%s\", command line \"%s\"", sig, info->si_code,
	     (int)info->si_pid, (int)info->si_uid, comm, command);
	struct sigaction plain;
	memset(&plain, 0, sizeof(plain));
	plain.sa_handler = SIG_DFL;
	syscall(SYS_rt_sigaction, sig, NULL, NULL, 8);
	signal(sig, SIG_DFL);
	sigset_t set;
	sigemptyset(&set);
	sigaddset(&set, sig);
	sigprocmask(SIG_UNBLOCK, &set, NULL);
	syscall(SYS_kill, getpid(), sig);
}

__attribute__((constructor)) static void started(void) {
	line("started");
	if (getenv("OBVR_EXIT_TRACE") == NULL) {
		return;
	}
	struct sigaction action;
	memset(&action, 0, sizeof(action));
	action.sa_sigaction = on_term;
	action.sa_flags = SA_SIGINFO;
	sigaction(SIGTERM, &action, NULL);
}

__attribute__((destructor)) static void ending(void) {
	line("exit handlers run (a normal exit)");
}
