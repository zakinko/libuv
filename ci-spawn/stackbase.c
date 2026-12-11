/* PR kern/60653 through uv_spawn(): the child's AT_STACKBASE must match
 * its own ps_strings, and the parent's getcontext() stack base must not
 * change across spawns. */
#include <sys/exec.h>
#include <sys/exec_elf.h>
#include <dlfcn.h>
#include <stdint.h>
#include <stdio.h>
#include <ucontext.h>
#include "uv.h"

extern struct ps_strings *__ps_strings;
static int64_t child_status;

static uintptr_t gc(void) {
  ucontext_t u;
  getcontext(&u);
  return (uintptr_t) u.uc_stack.ss_sp;
}

static uintptr_t av(void) {
  const AuxInfo* a;
  for (a = _dlauxinfo(); a != NULL && a->a_type != AT_NULL; a++)
    if (a->a_type == AT_STACKBASE)
      return a->a_v;
  return 0;
}

static uintptr_t ps(void) {
  return (uintptr_t) __ps_strings + sizeof(struct ps_strings);
}

static void exit_cb(uv_process_t* p, int64_t status, int sig) {
  child_status = status | sig;
  uv_close((uv_handle_t*) p, NULL);
}

int main(int argc, char** argv) {
  uv_process_options_t o = {0};
  uv_stdio_container_t io[3];
  uv_process_t p;
  char* args[3];
  uintptr_t before, after;
  int i, bad = 0, r;

  if (argc > 1) {
    printf("  child  ps_strings=%#lx AT_STACKBASE=%#lx %s\n",
           (unsigned long) ps(), (unsigned long) av(),
           av() == ps() ? "ok" : "WRONG");
    fflush(stdout);
    return av() != ps();
  }
  args[0] = argv[0];
  args[1] = "child";
  args[2] = NULL;
  for (i = 0; i < 3; i++) {
    io[i].flags = UV_INHERIT_FD;
    io[i].data.fd = i;
  }
  o.file = argv[0];
  o.args = args;
  o.exit_cb = exit_cb;
  o.stdio = io;
  o.stdio_count = 3;
  before = gc();
  for (i = 0; i < 3; i++) {
    if ((r = uv_spawn(uv_default_loop(), &p, &o)) != 0) {
      printf("uv_spawn: %s\n", uv_strerror(r));
      return 2;
    }
    uv_run(uv_default_loop(), UV_RUN_DEFAULT);
    bad |= child_status != 0;
  }
  after = gc();
  printf("  parent getcontext before=%#lx after=%#lx %s\n",
         (unsigned long) before, (unsigned long) after,
         before == after ? "ok" : "WRONG");
  bad |= before != after;
  printf("  => %s\n", bad ? "FAIL" : "PASS");
  return bad;
}
