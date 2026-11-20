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
