#include "c8/chip8.h"
#include "c8/font.h"

#include <errno.h>
#include <limits.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static void handle_interrupt(int sig);
static int  parse_clock_speed(const char* s);
static void set_interrupt_handler(void);
static void usage(const char* argv0, FILE* f, int status);

static C8*  c8;

int         main(int argc, char* argv[]) {
    c8 = c8_init(NULL, 0);
    if (!c8) {
        return EXIT_FAILURE;
    }

    int   opt;
    int   result;
    char* fontstr           = NULL;
    int   userDefinedQuirks = 0;

    /* Parse args */
    while ((opt = getopt(argc, argv, "c:df:hp:P:q:svV")) != -1) {
        switch (opt) {
        case 'c':
            if ((c8->tickSpeed = parse_clock_speed(optarg)) == -1) {
                fprintf(stderr, "Invalid clock speed: %s\n", optarg);
                return EXIT_FAILURE;
            }
            break;
        case 'd':
            c8->flags |= C8_FLAG_DEBUG;
            break;
        case 'f':
            fontstr = optarg;
            break;
        case 'h':
            usage(argv[0], stdout, EXIT_SUCCESS);
            break;
        case 'p':
            if (c8_load_palette_f(c8, optarg) != 0) {
                return EXIT_FAILURE;
            }
            break;
        case 'P':
            if (c8_load_palette_s(c8, optarg) != 0) {
                return EXIT_FAILURE;
            }
            break;
        case 's':
            c8->mode = C8_MODE_SCHIP;
            break;
        case 'v':
            c8->flags |= C8_FLAG_VERBOSE;
            break;
        case 'q':
            userDefinedQuirks = 1;
            if (c8_load_quirks(c8, optarg) != 0) {
                return EXIT_FAILURE;
            }
            break;
        case 'V':
            printf("%s %s\n", argv[0], c8_version());
            return 0;
        default:
            usage(argv[0], stderr, EXIT_FAILURE);
        }
    }

    if (optind != argc - 1) {
        usage(argv[0], stderr, EXIT_FAILURE);
    }

    if (!userDefinedQuirks && c8->mode == C8_MODE_CHIP8) {
        c8_load_quirks(c8, "vmcr");
    } else if (!userDefinedQuirks && c8->mode == C8_MODE_SCHIP) {
        c8_load_quirks(c8, "csjr");
    }

    if (fontstr && c8_set_fonts_s(c8, fontstr) != 0) {
        return EXIT_FAILURE;
    }

    if (c8_load_rom(c8, argv[optind]) != 0) {
        return EXIT_FAILURE;
    }

    if (c8_init_graphics()) {
        return EXIT_FAILURE;
    }

    set_interrupt_handler();
    result = c8_simulate(c8);
    c8_deinit(c8);

    return result == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}

/* Stop c8_simulate, so that main can restore the window or terminal */
static void handle_interrupt(int sig) { c8->running = 0; }

/* Returns -1 if s is not a positive decimal integer */
static int parse_clock_speed(const char* s) {
    char* end;
    errno      = 0;
    long speed = strtol(s, &end, 10);

    if (end == s || *end != '\0' || errno || speed <= 0 || speed > INT_MAX) {
        return -1;
    }
    return (int) speed;
}

static void set_interrupt_handler(void) {
#ifdef _WIN32
    signal(SIGINT, handle_interrupt);
#else
    /* Without SA_RESTART, this also interrupts the debugger waiting for input */
    struct sigaction sa = { 0 };
    sa.sa_handler       = handle_interrupt;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
#endif
}

static void usage(const char* argv0, FILE* f, int status) {
    fprintf(f,
            "Usage: %s [-dhsvV] [-c clockspeed] [-f small,big] [-p file] [-P colors] [-q quirks] "
            "file\n",
            argv0);
    exit(status);
}
