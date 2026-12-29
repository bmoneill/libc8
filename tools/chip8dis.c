#include "c8/chip8.h"
#include "c8/decode.h"

#include <stdint.h>
#include <stdlib.h>
#include <unistd.h>

int main(int argc, char* argv[]) {
    int   args = 0;
    int   opt;
    int   ret;
    char* outp = NULL;
    FILE* inf;
    FILE* outf = stdout;

    /* Parse args */
    while ((opt = getopt(argc, argv, "alo:V")) != -1) {
        switch (opt) {
        case 'a':
            args |= C8_DECODE_PRINT_ADDRESSES;
            break;
        case 'l':
            args |= C8_DECODE_DEFINE_LABELS;
            break;
        case 'o':
            outp = optarg;
            break;
        case 'V':
            printf("%s %s\n", argv[0], c8_version());
            exit(EXIT_SUCCESS);
        default:
            fprintf(stderr, "Usage: %s [-alV] [-o outputfile] file\n", argv[0]);
            exit(1);
        }
    }

    if (optind >= argc) {
        fprintf(stderr, "Error: no input file specified\n");
        exit(1);
    }

    inf = fopen(argv[optind], "rb");
    if (!inf) {
        fprintf(stderr, "Error: could not open file %s\n", argv[optind]);
        exit(1);
    }

    if (outp) {
        outf = fopen(outp, "w");
        if (!outf) {
            fprintf(stderr, "Error: could not open file %s\n", outp);
            fclose(inf);
            exit(1);
        }
    }

    ret = c8_decode(inf, outf, args);
    fclose(inf);
    if (outp) {
        fclose(outf);
    }
    return ret == 0 ? 0 : 1;
}
