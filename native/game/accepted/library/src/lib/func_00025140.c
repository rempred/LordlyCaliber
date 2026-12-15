/* Timer fields and list insertion reconstructed from ROM25140..251E0. */
typedef unsigned long long TimerTicks;
typedef struct Timer Timer;
struct Timer {
    Timer *next;
    Timer *prev;
    TimerTicks interval;
    TimerTicks value;
    void *queue;
    void *message;
};
extern Timer *__osTimerList;
extern TimerTicks func_000253d0(Timer *timer);
extern void func_00025370(TimerTicks value);

int func_00025140(Timer *timer, TimerTicks countdown, TimerTicks interval,
                  void *queue, void *message)
{
    TimerTicks next;
    timer->next = 0;
    timer->prev = 0;
    timer->value = countdown;
    timer->interval = interval;
    if (countdown == 0)
        timer->value = interval;
    timer->queue = queue;
    timer->message = message;
    next = func_000253d0(timer);
    if (__osTimerList->next == timer)
        func_00025370(next);
    return 0;
}
