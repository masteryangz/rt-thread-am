#include <am.h>
#include <klib.h>
#include <rtthread.h>

// static Context **switch_from = NULL;
// static Context **switch_to   = NULL;
struct rt_am_switch_info {
  Context **from;
  Context **to;
};


struct rt_am_wrapper_arg {
  void (*tentry)(void *);
  void *parameter;
  void (*texit)(void);
};

static void rt_am_thread_entry(void *arg) {
  struct rt_am_wrapper_arg *w = (struct rt_am_wrapper_arg *)arg;

  w->tentry(w->parameter);
  w->texit();

  /* 理论上永远不应到达 */
  assert(0);
}


static Context* ev_handler(Event e, Context *c) {
  switch (e.event) {
    case EVENT_YIELD:
    /*
      if (switch_from) {
        *switch_from = c;   // 保存当前上下文
      }
      if (switch_to) {
        c = *switch_to;     // 切换到目标上下文
      }
      switch_from = switch_to = NULL;
      return c;
    */
      struct rt_thread *self = rt_thread_self();
      struct rt_am_switch_info *info = (struct rt_am_switch_info *)(uintptr_t)self->user_data;

      if (info) {
        if (info->from) {
          *(info->from) = c;
        }
        if (info->to) {
          return *(info->to);
        }
      }
      return c;
    default: printf("Unhandled event ID = %d\n", e.event); assert(0);
  }
  return c;
}

void __am_cte_init() {
  cte_init(ev_handler);
}

void rt_hw_context_switch_to(rt_ubase_t to) {
  /*
  switch_from = NULL;
  switch_to   = (Context **)to;
  yield();
  */
  struct rt_thread *self = rt_thread_self();

  /* user_data 是整数，先保存成整数 */
  rt_ubase_t old_user_data = self->user_data;

  struct rt_am_switch_info info;
  info.from = NULL;
  info.to   = (Context **)to;

  /* 指针 → 整数 */
  self->user_data = (rt_ubase_t)(uintptr_t)&info;

  yield();

  self->user_data = old_user_data;
}

void rt_hw_context_switch(rt_ubase_t from, rt_ubase_t to) {
  /*
  switch_from = (Context **)from;
  switch_to   = (Context **)to;
  yield();
  */
  struct rt_thread *self = rt_thread_self();

  rt_ubase_t old_user_data = self->user_data;

  struct rt_am_switch_info info;
  info.from = (Context **)from;
  info.to   = (Context **)to;

  self->user_data = (rt_ubase_t)(uintptr_t)&info;

  /* 4. 触发自陷 */
  yield();

  /*
   * 5. 能回到这里，说明线程已经被切走又切回
   */

  /* 6. 恢复 user_data */
  self->user_data = old_user_data;
}

void rt_hw_context_switch_interrupt(void *context, rt_ubase_t from, rt_ubase_t to, struct rt_thread *to_thread) {
  assert(0);
}

rt_uint8_t *rt_hw_stack_init(void *tentry, void *parameter, rt_uint8_t *stack_addr, void *texit) {
  uintptr_t sp = (uintptr_t)stack_addr;
  sp &= ~(sizeof(uintptr_t) - 1);   // 对齐

  sp -= sizeof(struct rt_am_wrapper_arg);
  struct rt_am_wrapper_arg *arg = (struct rt_am_wrapper_arg *)sp;

  arg->tentry = tentry;
  arg->parameter = parameter;
  arg->texit = texit;

  Context *ctx = kcontext(
      (Area){
        .start = (void *)(sp - 4096),  // 线程栈区
        .end   = (void *)sp
      },
      rt_am_thread_entry,
      arg
  );

  return (rt_uint8_t *)ctx;
  // assert(0);
  // return NULL;
}
