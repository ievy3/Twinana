// SPDX-License-Identifier: GPL-3.0-or-later
// menutrim PID: has another glibc program call malloc_trim(0) once, so memory it freed but still holds goes back to
// the system. Only while its main thread waits in poll/sleep/wait (so it can't be inside malloc itself); else it gives up.
#define _GNU_SOURCE
#include <elf.h>
#include <errno.h>
#include <fcntl.h>
#include <stdint.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/ptrace.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#ifndef PTRACE_EVENT_STOP
#define PTRACE_EVENT_STOP 128
#endif
typedef struct { uint64_t x[31], sp, pc, pstate; } Regs;
typedef struct { __uint128_t v[32]; uint32_t sr, cr, pad[2]; } Fp;

static long rss(int pid, const char* key)
{
	char p[64], l[256]; long v = -1; snprintf(p, sizeof p, "/proc/%d/status", pid);
	FILE* f = fopen(p, "r"); if (!f) return -1;
	while (fgets(l, sizeof l, f)) if (!strncmp(l, key, strlen(key))) v = atol(l + strlen(key) + 1);
	fclose(f); return v;
}
static uint64_t symbol(const char* path, const char* name)	// its address in the file's own address space
{
	int fd = open(path, O_RDONLY | O_CLOEXEC); struct stat st; uint64_t r = 0;
	if (fd < 0 || fstat(fd, &st)) return 0;
	char* m = mmap(0, st.st_size, PROT_READ, MAP_PRIVATE, fd, 0); close(fd);
	if (m == MAP_FAILED) return 0;
	Elf64_Ehdr* e = (void*)m; Elf64_Shdr* s = (void*)(m + e->e_shoff);
	for (int i = 0; i < e->e_shnum && !r; i++) if (s[i].sh_type == SHT_DYNSYM)
	{
		Elf64_Sym* y = (void*)(m + s[i].sh_offset); const char* str = m + s[s[i].sh_link].sh_offset;
		for (size_t k = 0; k < s[i].sh_size / sizeof *y; k++)
			if (y[k].st_value && ELF64_ST_TYPE(y[k].st_info) == STT_FUNC && !strcmp(str + y[k].st_name, name)) { r = y[k].st_value; break; }
	}
	munmap(m, st.st_size); return r;
}
static int regs(int op, int pid, int type, void* p, size_t n) { struct iovec v = { p, n }; return ptrace(op, pid, (void*)(long)type, &v); }

int main(int argc, char** argv)
{
	int pid = argc > 1 ? atoi(argv[1]) : 0, st; char p[64], l[512], lib[256] = ""; uint64_t base = 0;
	// Refuse any target other than the stock BananaOS home menu.
	if (pid < 2 || argc != 2) return 2;
	snprintf(p, sizeof p, "/proc/%d/exe", pid);
	ssize_t len = readlink(p, l, sizeof l - 1);
	if (len <= 0) return 2;
	l[len] = 0;
	if (strcmp(l, "/usr/bin/banana-ui")) return 2;
	snprintf(p, sizeof p, "/proc/%d/maps", pid);
	FILE* f = fopen(p, "r"); if (!f) return 2;
	while (fgets(l, sizeof l, f))
	{
		unsigned long a, off; char path[256] = "";
		if (sscanf(l, "%lx-%*x %*s %lx %*s %*s %255s", &a, &off, path) >= 2 && !off && strstr(path, "/libc.so.6")) { base = a; strcpy(lib, path); break; }
	}
	fclose(f);
	uint64_t fn = base ? symbol(lib, "malloc_trim") : 0;
	if (!fn) { puts("no malloc_trim"); return 2; }
	fn += base;
	// not to be ended half way: the other program would be left inside the call
	signal(SIGHUP, SIG_IGN); signal(SIGINT, SIG_IGN); signal(SIGTERM, SIG_IGN); signal(SIGPIPE, SIG_IGN);
	long before = rss(pid, "VmRSS");
	for (int tries = 0; tries < 50; tries++, usleep(100000))
	{
		if (ptrace(PTRACE_SEIZE, pid, 0, 0)) { perror("seize"); return 3; }
		if (ptrace(PTRACE_INTERRUPT, pid, 0, 0) || waitpid(pid, &st, __WALL) != pid || !WIFSTOPPED(st)) { perror("stop"); return 3; }
		if (st >> 16 != PTRACE_EVENT_STOP) { ptrace(PTRACE_DETACH, pid, 0, (void*)(long)WSTOPSIG(st)); continue; }	// (a signal came first)
		Regs o, r; Fp fp;
		// stopped in a system call the kernel will start again: pc is at its svc and the arguments are back in place
		int ok = !regs(PTRACE_GETREGSET, pid, NT_PRSTATUS, &o, sizeof o) && !regs(PTRACE_GETREGSET, pid, NT_PRFPREG, &fp, sizeof fp);
		errno = 0; uint32_t in = ok ? (uint32_t)ptrace(PTRACE_PEEKTEXT, pid, (void*)o.pc, 0) : 0;
		uint64_t nr = o.x[8];
		// ppoll, nanosleep, clock_nanosleep, wait4, waitid, epoll_pwait
		if (!ok || errno || in != 0xd4000001 || !(nr == 73 || nr == 101 || nr == 115 || nr == 260 || nr == 95 || nr == 22)) { ptrace(PTRACE_DETACH, pid, 0, 0); continue; }
		r = o; r.pc = fn; r.x[0] = 0; r.x[30] = 0; r.sp = (o.sp - 1024) & ~15ull; r.pstate &= ~0xc00ull;	// (returns to 0: the fault ends it)
		struct timespec a, b; clock_gettime(CLOCK_MONOTONIC, &a);
		if (regs(PTRACE_SETREGSET, pid, NT_PRSTATUS, &r, sizeof r)) { ptrace(PTRACE_DETACH, pid, 0, 0); return 3; }
		long sig = 0; int done = 0;
		while (!done)
		{
			if (ptrace(PTRACE_CONT, pid, 0, (void*)sig)) return 4;
			if (waitpid(pid, &st, __WALL) != pid || !WIFSTOPPED(st)) return 4;
			sig = (st >> 16) ? 0 : WSTOPSIG(st);
			Regs n; if (sig == SIGSEGV && !regs(PTRACE_GETREGSET, pid, NT_PRSTATUS, &n, sizeof n) && n.pc == 0) { r = n; done = 1; }
		}
		clock_gettime(CLOCK_MONOTONIC, &b);
		regs(PTRACE_SETREGSET, pid, NT_PRFPREG, &fp, sizeof fp); regs(PTRACE_SETREGSET, pid, NT_PRSTATUS, &o, sizeof o);
		ptrace(PTRACE_DETACH, pid, 0, 0);
		printf("trimmed %d: returned %d, %ld -> %ld KB in %.0f ms (try %d)\n", pid, (int)r.x[0], before, rss(pid, "VmRSS"),
			(b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6, tries + 1);
		return 0;
	}
	puts("never idle: left alone"); return 1;
}
