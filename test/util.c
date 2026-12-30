#include <stdio.h>
#include <string.h>
#include <unistd.h>

#ifdef _WIN32
#include <io.h>
#define DUP(fd)       _dup(fd)
#define DUP2(fd, fd2) _dup2(fd, fd2)
#define CLOSE(fd)     _close(fd)
#define FILENO(f)     _fileno(f)
#else
#define DUP(fd)       dup(fd)
#define DUP2(fd, fd2) dup2(fd, fd2)
#define CLOSE(fd)     close(fd)
#define FILENO(f)     fileno(f)
#endif

// These macros send stdout and stderr to a temporary file and put them back.
// Whatever was printed in between is stored in stdio_buffer. Do not use
// assertions in between, since a failure would skip the restore.
#define REDIRECT_STDOUT redirect_stream(stdout)
#define RESTORE_STDOUT  restore_stream(stdout)
#define REDIRECT_STDERR redirect_stream(stderr)
#define RESTORE_STDERR  restore_stream(stderr)

#define TEST_DATA_DIR_1 "test/data/"
#define TEST_DATA_DIR_2 "data/"
#define TEST_DATA_DIR_3 "../test/data/"
#define TEST_DATA_DIR_4 "../../test/data/"
#define BUFFER_LENGTH   1024

static const char* paths[] = { TEST_DATA_DIR_1, TEST_DATA_DIR_2, TEST_DATA_DIR_3, TEST_DATA_DIR_4 };
static char        path_buffer[64];
static char        stdio_buffer[8192];
static FILE*       stdio_file;
static int         stdio_fd = -1;

int                c8_init_graphics(void) { return 0; }

char*              get_path(const char* filename) {
    for (int i = 0; i < 4; i++) {
        sprintf(path_buffer, "%s%s", paths[i], filename);
        if (access(path_buffer, F_OK) == 0) {
            return path_buffer;
        }
    }
    return NULL;
}

void redirect_stream(FILE* stream) {
    memset(stdio_buffer, 0, sizeof(stdio_buffer));
    fflush(stream);
    stdio_file = tmpfile();
    if (!stdio_file) {
        return;
    }
    stdio_fd = DUP(FILENO(stream));
    DUP2(FILENO(stdio_file), FILENO(stream));
}

void restore_stream(FILE* stream) {
    fflush(stream);
    if (!stdio_file) {
        return;
    }
    DUP2(stdio_fd, FILENO(stream));
    CLOSE(stdio_fd);
    rewind(stdio_file);
    size_t len        = fread(stdio_buffer, 1, sizeof(stdio_buffer) - 1, stdio_file);
    stdio_buffer[len] = '\0';
    fclose(stdio_file);
    stdio_file = NULL;
}
