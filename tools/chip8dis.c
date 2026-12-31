#include "c8/chip8.h"
#include "c8/decode.h"

#include <stdint.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>

static int is_same_file(FILE* f, const char* path);
static int write_output(FILE* src, const char* path);

int        main(int argc, char* argv[]) {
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
        if (is_same_file(inf, outp)) {
            fprintf(stderr, "Error: output file %s is the input file\n", outp);
            fclose(inf);
            exit(1);
        }

        /* Leave the output file alone until the ROM has been disassembled */
        outf = tmpfile();
        if (!outf) {
            fprintf(stderr, "Error: could not create temporary file\n");
            fclose(inf);
            exit(1);
        }
    }

    ret = c8_decode(inf, outf, args);
    fclose(inf);
    if (outp) {
        if (ret == 0) {
            ret = write_output(outf, outp);
        }
        fclose(outf);
    }
    return ret == 0 ? 0 : 1;
}

/* Returns 1 if path names the file which is open as f */
static int is_same_file(FILE* f, const char* path) {
    struct stat a;
    struct stat b;

    if (fstat(fileno(f), &a) != 0 || stat(path, &b) != 0) {
        return 0;
    }
    /* Windows has no inode numbers, and reports 0 */
    return a.st_ino != 0 && a.st_dev == b.st_dev && a.st_ino == b.st_ino;
}

/* Copy the contents of src to the file at path. Returns 0 on success */
static int write_output(FILE* src, const char* path) {
    char   buf[BUFSIZ];
    size_t len;
    FILE*  dst = fopen(path, "w");

    if (!dst) {
        fprintf(stderr, "Error: could not open file %s\n", path);
        return 1;
    }

    rewind(src);
    while ((len = fread(buf, 1, sizeof(buf), src)) > 0) {
        fwrite(buf, 1, len, dst);
    }

    int failed = ferror(src) || ferror(dst);
    if (fclose(dst) != 0 || failed) {
        fprintf(stderr, "Error: could not write file %s\n", path);
        return 1;
    }
    return 0;
}
