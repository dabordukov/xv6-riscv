#include "kernel/types.h"
#include "kernel/stat.h"
#include "user/user.h"

#define PGSIZE 4096
#define PTE_A  (1L << 6)
#define PTE_D  (1L << 7)

volatile int global = 1111;

void pteclear_checked(void *addr, uint64 len, int flags);

int
main(int argc, char *argv[])
{
  volatile int local = 10;
  volatile char arr[1024];
  arr[0] = 'a';

  printf("============== PAGE TABLE AT START ==============\n");
  ptdump();

  int heap_size = 3 * PGSIZE;
  volatile char *heap_arr = sbrk(heap_size);
  if (heap_arr == (char *)-1) {
    fprintf(2, "sbrk failed\n");
    exit(1);
  }

  printf(
    "\n============== AFTER HEAP ALLOCATION (sbrk +3 pages) ==============\n");
  ptdump();

  pteclear_checked((void *)&global, sizeof(global), PTE_A | PTE_D);
  pteclear_checked((void *)&local, sizeof(local), PTE_A | PTE_D);
  pteclear_checked((void *)arr, sizeof(arr), PTE_A | PTE_D);
  pteclear_checked((void *)heap_arr, heap_size, PTE_A | PTE_D);

  printf(
    "\n============== AFTER CLEARING A AND D FLAGS ON ALL PAGES ==============\n");
  ptdump();

  int sum = 0;
  sum += global;
  sum += arr[500];
  sum += heap_arr[0];
  sum += heap_arr[PGSIZE + 100];
  sum += heap_arr[2 * PGSIZE + 5];

  printf(
    "\n============== AFTER READING DATA (A flag appears, sum=%d) ==============\n",
    sum);
  ptdump();

  global = 99;
  local = 20;
  arr[500] = 'z';
  heap_arr[0] = 'X';
  heap_arr[PGSIZE + 100] = 'Y';
  heap_arr[2 * PGSIZE + 5] = 'Z';

  printf(
    "\n============== AFTER MODIFYING DATA (A and D flags appear) ==============\n");
  ptdump();

  pteclear_checked((void *)&global, sizeof(global), PTE_A | PTE_D);
  pteclear_checked((void *)&local, sizeof(local), PTE_A | PTE_D);
  pteclear_checked((void *)arr, sizeof(arr), PTE_A | PTE_D);
  pteclear_checked((void *)heap_arr, heap_size, PTE_A | PTE_D);
  printf(
    "\n============== AFTER CLEARING A AND D FLAGS ON ALL PAGES ==============\n");
  ptdump();

  sbrk(-heap_size);

  printf(
    "\n============== AFTER FREEING MEMORY (sbrk -3 pages) ==============\n");
  ptdump();

  exit(0);
}

void
pteclear_checked(void *addr, uint64 len, int flags)
{
  int ret = pteclear(addr, len, flags);
  if (ret < 0) {
    fprintf(2, "pteclear failed with return value: %d\n", ret);
    exit(1);
  }
}
