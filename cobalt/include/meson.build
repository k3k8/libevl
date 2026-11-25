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
    'cobalt/unistd.h',
    'cobalt/wrappers.h',
]

install_headers(
    libcobalt_headers,
    subdir : 'cobalt'
)

libcobalt_sys_headers = [
    'cobalt/sys/time.h',
    'cobalt/sys/timerfd.h',
]

install_headers(
    libcobalt_sys_headers,
    subdir : 'cobalt/sys'
)

libcobalt_shadow_incdirs = include_directories('cobalt/shadow')

libcobalt_shadow_headers = [
    'cobalt/shadow/mqueue.h',
    'cobalt/shadow/pthread.h',
    'cobalt/shadow/sched.h',
    'cobalt/shadow/semaphore.h',
    'cobalt/shadow/signal.h',
    'cobalt/shadow/stdio.h',
    'cobalt/shadow/syslog.h',
    'cobalt/shadow/time.h',
    'cobalt/shadow/unistd.h',
]

install_headers(
    libcobalt_shadow_headers,
    subdir : 'cobalt/shadow'
)

libcobalt_shadow_sys_headers = [
    'cobalt/shadow/sys/time.h',
    'cobalt/shadow/sys/timerfd.h',
]

install_headers(
    libcobalt_shadow_sys_headers,
    subdir : 'cobalt/shadow/sys'
)

if build_compat
    libcobalt_compat_headers = [
        'cobalt/compat/pthread.h',
        'cobalt/compat/sched.h',
        'cobalt/compat/unistd.h',
    ]

    install_headers(
        libcobalt_compat_headers,
        subdir : 'cobalt/compat'
    )

    libcobalt_compat_sys_headers = [
        'cobalt/compat/sys/cobalt.h',
        'cobalt/compat/sys/ioctl.h',
        'cobalt/compat/sys/select.h',
    ]

    install_headers(
        libcobalt_compat_sys_headers,
        subdir : 'cobalt/compat/sys'
    )
endif
