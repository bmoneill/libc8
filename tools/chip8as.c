#include "c8/chip8.h"
#include "c8/encode.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

static int   assemble(const char*, const char*, int);
static char* dynamic_load(FILE*);

int          main(int argc, char* argv[]) {
    int         opt;
    int         args    = 0;
    const char* outpath = "a.c8";

    /* Parse args */
    while ((opt = getopt(argc, argv, "o:vV")) != -1) {
        switch (opt) {
        case 'o':
            outpath = optarg;
            break;
        case 'v':
            args |= C8_ARG_VERBOSE;
            break;
        case 'V':
            printf("%s %s\n", argv[0], c8_version());
            exit(EXIT_SUCCESS);
        default:
            fprintf(stderr, "Usage: %s [-vV] [-o outputfile] [file]\n", argv[0]);
            exit(1);
        }
    }

    if (argc - optind > 1) {
        fprintf(stderr, "Usage: %s [-vV] [-o outputfile] [file]\n", argv[0]);
        exit(1);
    }

    const char* inpath = optind < argc ? argv[optind] : NULL;
    return assemble(inpath, outpath, args) ? EXIT_SUCCESS : EXIT_FAILURE;
}

/**
 * @brief Assemble contents in input file and write to output file
 *
 * @param inpath path to input file, or NULL to read from standard input
 * @param outpath path to output file
 * @param args CLI args
 *
 * @return 1 if success, 0 otherwise
 */
static int assemble(const char* inpath, const char* outpath, int args) {
    FILE*   in = stdin;
    FILE*   out;
    char*   input;
    uint8_t output[C8_MEMSIZE - C8_PROG_START];
    int     len;

    if (inpath && !(in = fopen(inpath, "r"))) {
        fprintf(stderr, "Failed to load input file\n");
        return 0;
    }

    input = dynamic_load(in);
    if (inpath) {
        fclose(in);
    }
    if (!input) {
        fprintf(stderr, "Failed to read input file\n");
        return 0;
    }

    len = c8_encode(input, output, sizeof(output), args);
    free(input);
    if (len < 0) {
        return 0;
    }

    /* Only create the output file once there is something to write to it */
    if (!(out = fopen(outpath, "wb"))) {
        fprintf(stderr, "Failed to load output file\n");
        return 0;
    }

    int written = fwrite(output, 1, len, out);
    if (fclose(out) != 0 || written != len) {
        fprintf(stderr, "Failed to write output file\n");
        return 0;
    }

    return 1;
}

/**
 * @brief Dynamically load an entire file into a string
 *
 * @param f file to load
 * @return pointer to string, or NULL if the file could not be read or is not text
 */
static char* dynamic_load(FILE* f) {
    size_t capacity = BUFSIZ;
    size_t len      = 0;
    char*  buf      = (char*) malloc(capacity);
    char*  newbuf;
    int    ch;

    while (buf && (ch = fgetc(f)) != EOF) {
        if (ch == '\0') {
            // The rest of the file would be ignored
            free(buf);
            return NULL;
        }

        if (len >= capacity - 1) {
            capacity *= 2;
            newbuf = (char*) realloc(buf, capacity);
            if (!newbuf) {
                free(buf);
                return NULL;
            }
            buf = newbuf;
        }

        buf[len++] = ch;
    }

    if (!buf || ferror(f)) {
        free(buf);
        return NULL;
    }

    buf[len] = '\0';
    return buf;
}
