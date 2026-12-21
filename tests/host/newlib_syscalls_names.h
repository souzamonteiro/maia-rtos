/* Keep the emulated newlib calls separate from libc. Linux declares these
 * parameters nonnull, while the target must report EFAULT or EBADF. */
/* Expose S_IFCHR for the target fstat implementation on glibc. */
#define _XOPEN_SOURCE 700
#define _POSIX_C_SOURCE 200809L
#include <dirent.h>
#include <time.h>

#define clock_gettime maia_test_clock_gettime
#define readdir maia_test_readdir
#define closedir maia_test_closedir
int maia_test_clock_gettime(clockid_t, struct timespec *);
struct dirent *maia_test_readdir(DIR *);
int maia_test_closedir(DIR *);
