libcobalt_incdirs = include_directories('.')

libcobalt_headers = [
    'cobalt/cond.h',
    'cobalt/mqueue.h',
    'cobalt/mutex.h',
    'cobalt/pthread.h',
    'cobalt/sched.h',
    'cobalt/semaphore.h',
    'cobalt/signal.h',
    'cobalt/stdio.h',
    'cobalt/syslog.h',
    'cobalt/time.h',
    'cobalt/wrappers.h',
]

install_headers(
    libcobalt_headers,
    subdir : 'cobalt'
)

libcobalt_sys_headers = [
    'cobalt/sys/timerfd.h',
]

install_headers(
    libcobalt_sys_headers,
    subdir : 'cobalt/sys'
)
