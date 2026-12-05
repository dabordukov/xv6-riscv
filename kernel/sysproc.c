#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "proc.h"
#include "vm.h"
#include "vmflags.h"

uint64
sys_exit(void)
{
  int n;
  argint(0, &n);
  kexit(n);
  return 0; // not reached
}

uint64
sys_getpid(void)
{
  return myproc()->pid;
}

uint64
sys_fork(void)
{
  return kfork();
}

uint64
sys_wait(void)
{
  uint64 p;
  argaddr(0, &p);
  return kwait(p);
}

uint64
sys_sbrk(void)
{
  uint64 addr;
  int t;
  int n;

  argint(0, &n);
  argint(1, &t);
  addr = myproc()->sz;

  if (t == SBRK_EAGER || n < 0) {
    if (growproc(n) < 0) {
      return -1;
    }
  } else {
    // Lazily allocate memory for this process: increase its memory
    // size but don't allocate memory. If the processes uses the
    // memory, vmfault() will allocate it.
    if (addr + n < addr)
      return -1;
    if (addr + n > TRAPFRAME)
      return -1;
    myproc()->sz += n;
  }
  return addr;
}

uint64
sys_pause(void)
{
  int n;
  uint ticks0;

  argint(0, &n);
  if (n < 0)
    n = 0;
  acquire(&tickslock);
  ticks0 = ticks;
  while (ticks - ticks0 < n) {
    if (killed(myproc())) {
      release(&tickslock);
      return -1;
    }
    sleep_prepare(&ticks);
    release(&tickslock);
    sleep();
    acquire(&tickslock);
  }
  release(&tickslock);
  return 0;
}

uint64
sys_kill(void)
{
  int pid;

  argint(0, &pid);
  return kkill(pid);
}

// return how many clock tick interrupts have occurred
// since start.
uint64
sys_uptime(void)
{
  uint xticks;

  acquire(&tickslock);
  xticks = ticks;
  release(&tickslock);
  return xticks;
}

// Печать индекса в формате 0xXXX (3 16-цифры)
static void
print_hex_index(int i)
{
  printk("0x");
  if (i < 0x10)
    printk("00");
  else if (i < 0x100)
    printk("0");
  printk("%x", i);
}

static void
ptdump_walk(pagetable_t pagetable, int level)
{
  for (int i = 0; i < 512; i++) {
    pte_t pte = pagetable[i];
    if (pte & PTE_V) {
      for (int j = 0; j < (2 - level) * 9; j++)
        printk(".");

      print_hex_index(i);

      printk(" -> %p ", (void *)PTE2PA(pte));

      char flags[8];
      flags[0] = (pte & PTE_R) ? 'R' : '_';
      flags[1] = (pte & PTE_W) ? 'W' : '_';
      flags[2] = (pte & PTE_X) ? 'X' : '_';
      flags[3] = (pte & PTE_U) ? 'U' : '_';
      flags[4] = (pte & PTE_G) ? 'G' : '_';
      flags[5] = (pte & PTE_A) ? 'A' : '_';
      flags[6] = (pte & PTE_D) ? 'D' : '_';
      flags[7] = 0;
      printk("%s\n", flags);

      if ((pte & (PTE_R | PTE_W | PTE_X)) == 0 && level > 0) {
        ptdump_walk((pagetable_t)PTE2PA(pte), level - 1);
      }
    }
  }
}

uint64
sys_ptdump(void)
{
  struct proc *p = myproc();
  printk("PAGETABLE %p\n", (void *)p->pagetable);
  ptdump_walk(p->pagetable, 2);
  return 0;
}

uint64
sys_pteclear(void)
{
  uint64 addr = 0;
  uint64 len = 0;
  int flags = 0;
  argaddr(0, &addr);
  argaddr(1, &len);
  argint(2, &flags);

  return pteclear(myproc()->pagetable, addr, len, flags);
}

uint64
sys_vm_check(void)
{
  uint64 va;
  int len, flags;

  argaddr(0, &va);
  argint(1, &len);
  argint(2, &flags);

  if (flags <= 0 || (flags & ~(VM_ACCESSED | VM_DIRTY)))
    return -1;

  uint64 mask = 0;
  if (flags & VM_ACCESSED)
    mask |= PTE_A;
  if (flags & VM_DIRTY)
    mask |= PTE_D;

  if (len <= 0 || va >= MAXVA || va + len > MAXVA)
    return -1;

  pagetable_t pt = myproc()->pagetable;
  uint64 first = PGROUNDDOWN(va);
  uint64 last = PGROUNDDOWN(va + len - 1);
  int found = 0;

  for (uint64 a = first;; a += PGSIZE) {
    pte_t *pte = walk(pt, a, 0);
    if (pte == 0 || (*pte & PTE_V) == 0 || (*pte & PTE_U) == 0)
      return -1;
    if ((*pte & mask) != 0)
      found = 1;
    if (a == last)
      break;
  }
  return found;
}
