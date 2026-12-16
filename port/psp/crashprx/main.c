// The SA PSP port's crash catcher, reVC-psp's (dca3-optimizations branch, src/skel/psp/crashprx): a small kernel
// module the game loads at start. When the game crashes (an exception the PSP would freeze on), it writes the
// registers and the stack to gta_sa_crash.txt (in User Files, or the ISO's save folder) and shows them on screen, so
// the place in the code can be found (port/psp/tools/crash2line.sh).
//
// Before that, a load or store at an address its size doesn't divide (PC's code reads packed data in place, which x86
// allows; PPSSPP doesn't check, a real PSP's CPU raises an address error) is done here a byte at a time, as Linux does
// on MIPS, and the thread goes on: lh, lhu, lw, sh, sw, lwc1 and swc1, in a branch's delay slot too. Each place is
// recorded (the first 32, in the game's memory: platform/pspcrash.cpp logs them) so the code can be fixed.
#include <pspkernel.h>
#include <pspdebug.h>
#include <pspdisplay.h>
#include <string.h>

PSP_MODULE_INFO("gtasacrash", 0x1006, 1, 0);
PSP_MAIN_THREAD_ATTR(0);

static char crashPath[200];
static char buf[4096];

// tiny formatter (the kernel's libc has no printf): %08x and text only
static int
append(int n, const char *fmt, unsigned a, unsigned b, unsigned c, unsigned d)
{
	unsigned v[4] = { a, b, c, d };
	int k = 0;
	for(const char *p = fmt; *p && n < (int)sizeof(buf) - 12; p++){
		if(p[0] == '%' && p[1] == '0' && p[2] == '8' && p[3] == 'x'){
			unsigned x = k < 4 ? v[k++] : 0;
			for(int i = 7; i >= 0; i--)
				buf[n++] = "0123456789abcdef"[(x >> (i*4)) & 15];
			p += 3;
		}else
			buf[n++] = *p;
	}
	buf[n] = 0;
	return n;
}

PspDebugRegBlock crashRegs;
volatile unsigned int crashFlag;
unsigned int crashParkAddr;

// the game's record of the unaligned accesses done here (platform/pspcrash.cpp's PspUnalignedLog)
typedef struct {
	volatile unsigned int count;	// places recorded
	volatile unsigned int total;	// accesses done
	unsigned int epc[32];		// the instruction's address
	unsigned int addr[32];		// the address it used (the first time)
} UnalignedLog;
static UnalignedLog *unalignedLog;

// the C code's stack while it runs in the exception (the thread's own isn't touched)
unsigned int crashFixStack[512] __attribute__((aligned(16)));

// memory a game's load or store can reach: user RAM (32 MB, 64 on later models; cached and not), the scratchpad, VRAM
static int
gameMemory(unsigned a, unsigned n)
{
	unsigned e = a + n;
	if(e < a)
		return 0;
	return (a >= 0x08400000 && e <= 0x0C000000) || (a >= 0x48400000 && e <= 0x4C000000) ||
		(a >= 0x00010000 && e <= 0x00014000) || (a >= 0x04000000 && e <= 0x04800000) ||
		(a >= 0x44000000 && e <= 0x44800000);
}

// where a branch at pc goes (its delay slot held the access); 0 if it's not one of these
static int
branchNext(PspDebugRegBlock *regs, unsigned pc, unsigned *next)
{
	unsigned br = *(unsigned*)pc;
	unsigned op = br >> 26, rs = (br >> 21) & 31, rt = (br >> 16) & 31;
	int s = (int)regs->r[rs], t = (int)regs->r[rt];
	unsigned taken = pc + 4 + ((unsigned)(int)(short)(br & 0xffff) << 2), fall = pc + 8;
	int cond;
	switch(op){
	case 0:	// jr, jalr
		if((br & 63) == 8){
			*next = regs->r[rs];
			return 1;
		}
		if((br & 63) == 9){
			*next = regs->r[rs];
			if((br >> 11) & 31)
				regs->r[(br >> 11) & 31] = pc + 8;
			return 1;
		}
		return 0;
	case 1:	// bltz, bgez, their likely and linking forms
		if((rt & 0x0c) != 0)
			return 0;
		cond = (rt & 1) ? s >= 0 : s < 0;
		if(rt & 0x10)
			regs->r[31] = pc + 8;
		*next = cond ? taken : fall;
		return 1;
	case 2: case 3:	// j, jal
		if(op == 3)
			regs->r[31] = pc + 8;
		*next = ((pc + 4) & 0xF0000000) | ((br & 0x3ffffff) << 2);
		return 1;
	case 4: case 0x14: cond = s == t; break;	// beq(l)
	case 5: case 0x15: cond = s != t; break;	// bne(l)
	case 6: case 0x16: cond = s <= 0; break;	// blez(l)
	case 7: case 0x17: cond = s > 0; break;		// bgtz(l)
	case 0x11:	// bc1f, bc1t (and likely): the FPU's condition
		if(rs != 8)
			return 0;
		cond = (regs->fsr >> 23) & 1;
		if(!(rt & 1))
			cond = !cond;
		break;
	default:
		return 0;
	}
	*next = cond ? taken : fall;
	return 1;
}

// An address error from an unaligned load or store, done here: 1 if it was (the registers in regs updated, epc past
// it), 0 for a crash (an address the game can't reach, an instruction fetch, anything else)
int
crashFixUnaligned(PspDebugRegBlock *regs)
{
	unsigned code = (regs->cause >> 2) & 31;
	if(code != 4 && code != 5)	// AdEL, AdES
		return 0;
	unsigned pc = regs->epc;
	int delay = (regs->cause >> 31) & 1;
	unsigned at = delay ? pc + 4 : pc;
	if((pc & 3) || !gameMemory(pc, 8) || regs->badvaddr == at || regs->badvaddr == pc)
		return 0;
	unsigned insn = *(unsigned*)at;
	unsigned op = insn >> 26, rs = (insn >> 21) & 31, rt = (insn >> 16) & 31;
	unsigned addr = regs->r[rs] + (unsigned)(int)(short)(insn & 0xffff);
	unsigned size;
	switch(op){
	case 0x21: case 0x25: case 0x29: size = 2; break;		// lh, lhu, sh
	case 0x23: case 0x2b: case 0x31: case 0x39: size = 4; break;	// lw, sw, lwc1, swc1
	default: return 0;
	}
	if(!(addr & (size - 1)) || !gameMemory(addr, size))
		return 0;
	unsigned next = pc + 4;
	if(delay && !branchNext(regs, pc, &next))
		return 0;
	volatile unsigned char *p = (volatile unsigned char*)addr;
	unsigned v;
	switch(op){
	case 0x21:
		v = p[0] | (p[1] << 8);
		if(rt)
			regs->r[rt] = (unsigned)(int)(short)v;
		break;
	case 0x25:
		v = p[0] | (p[1] << 8);
		if(rt)
			regs->r[rt] = v;
		break;
	case 0x23: case 0x31:
		v = p[0] | (p[1] << 8) | (p[2] << 16) | ((unsigned)p[3] << 24);
		if(op == 0x31)
			memcpy(&regs->fpr[rt], &v, 4);
		else if(rt)
			regs->r[rt] = v;
		break;
	case 0x29:
		v = regs->r[rt];
		p[0] = v;
		p[1] = v >> 8;
		break;
	default:	// sw, swc1
		if(op == 0x39)
			memcpy(&v, &regs->fpr[rt], 4);
		else
			v = regs->r[rt];
		p[0] = v;
		p[1] = v >> 8;
		p[2] = v >> 16;
		p[3] = v >> 24;
		break;
	}
	regs->epc = next;
	UnalignedLog *log = unalignedLog;
	if(log){
		log->total++;
		unsigned n = log->count, i;
		for(i = 0; i < n && log->epc[i] != at; i++)
			;
		if(i == n && n < 32){
			log->epc[n] = at;
			log->addr[n] = addr;
			log->count = n + 1;
		}
	}
	return 1;
}
void crashExceptionHandler(void);
int sceKernelRegisterDefaultExceptionHandler(void *func);

static void
report(PspDebugRegBlock *regs)
{
	int n = 0;
	n = append(n, "GTA SA CRASH: exception cause %08x epc %08x badvaddr %08x ra %08x\n",
		regs->cause, regs->epc, regs->badvaddr, regs->r[31]);
	n = append(n, "sp %08x status %08x fsr %08x fir %08x\n", regs->r[29], regs->status, regs->fsr, regs->fir);
	for(int i = 0; i < 32; i += 4)
		n = append(n, "%08x %08x %08x %08x\n", regs->r[i], regs->r[i+1], regs->r[i+2], regs->r[i+3]);
	// return addresses on the stack (the code addresses among them)
	unsigned sp = regs->r[29];
	if(sp >= 0x08800000 && sp < 0x0C000000 - 1024){	// (64 MB: PSP-2000 and later, Vita)
		n = append(n, "stack:\n", 0, 0, 0, 0);
		unsigned *s = (unsigned*)sp;
		for(int i = 0; i < 256; i += 4)
			n = append(n, "%08x %08x %08x %08x\n", s[i], s[i+1], s[i+2], s[i+3]);
	}
	// on the screen first (it needs nothing but the display), then the file: a write the Memory Stick never finished
	// left nothing at all before. A photo of the screen is the report then
	pspDebugScreenInit();
	pspDebugScreenSetBackColor(0x00400000);
	pspDebugScreenSetTextColor(0xFFFFFFFF);
	pspDebugScreenClear();
	pspDebugScreenPuts("GTA San Andreas crashed. Writing gta_sa_crash.txt...\n");
	pspDebugScreenPuts("If this line stays, take a photo of this screen.\n\n");
	char save = buf[1500];
	buf[1500] = 0;
	pspDebugScreenPuts(buf);
	buf[1500] = save;
	if(crashPath[0]){
		SceUID fd = sceIoOpen(crashPath, PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
		if(fd >= 0){
			sceIoWrite(fd, buf, n);
			sceIoClose(fd);
			pspDebugScreenSetXY(0, 0);
			pspDebugScreenPuts("GTA San Andreas crashed. Saved to gta_sa_crash.txt   \n");
			pspDebugScreenPuts("Please send it. Hold the power switch to turn off.  \n");
		}
	}
}

// waits for the exception handler's flag, then writes the report
static int
watcher(SceSize args, void *argp)
{
	for(;;){
		if(crashFlag){
			report(&crashRegs);
			for(;;)
				sceKernelDelayThread(1000000);
		}
		sceKernelDelayThread(50000);
	}
	return 0;
}

// args: the path of gta_sa_crash.txt, a 0, then the address (4 bytes) of
// the game's parking loop for the crashed thread, and (4 bytes, if there) of
// its record of the unaligned accesses
int
module_start(SceSize args, void *argp)
{
	const char *a = (const char*)argp;
	if(args < 6 || argp == 0)
		return -1;
	int len = 0;
	while(len < (int)args && a[len] && len < (int)sizeof(crashPath) - 1){
		crashPath[len] = a[len];
		len++;
	}
	crashPath[len] = 0;
	if(len + 1 + 4 > (int)args)
		return -2;
	memcpy(&crashParkAddr, a + len + 1, 4);
	if(len + 1 + 8 <= (int)args){
		unsigned log;
		memcpy(&log, a + len + 1 + 4, 4);
		if(gameMemory(log, sizeof(UnalignedLog)) && !(log & 3))
			unalignedLog = (UnalignedLog*)log;
	}
	SceUID th = sceKernelCreateThread("gtasacrashwatch", watcher, 0x08, 0x2000, 0, 0);	// above every game thread
	if(th >= 0)
		sceKernelStartThread(th, 0, 0);
	return sceKernelRegisterDefaultExceptionHandler((void*)((unsigned)crashExceptionHandler | 0x80000000));
}

int
module_stop(SceSize args, void *argp)
{
	return 0;
}

// pspdebug's printf wants this; it isn't used for anything that matters
#include <stdarg.h>
int
vsnprintf(char *out, unsigned int size, const char *fmt, va_list ap)
{
	unsigned int i;
	for(i = 0; fmt[i] && i + 1 < size; i++)
		out[i] = fmt[i];
	if(size) out[i] = 0;
	return i;
}
