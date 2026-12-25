#include <float.h>
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MAX_VALUE = 10 };
typedef unsigned long long Count;

typedef struct {
    long double value;
    Count count;
    long double remainder;
    long double quotient;
} NumberGroup;

typedef struct {
    NumberGroup group;
    Count rows;
    Count columns;
} Grid;

static Grid make_grid(NumberGroup group) {
    if (!group.count) return (Grid){group, 1, 1};
    Count low = 1, high = group.count;
    // Find the smallest width whose square fits the count, without overflow.
    while (low < high) {
        Count mid = low + (high - low) / 2;
        if (mid > (group.count - 1) / mid)
            high = mid;
        else
            low = mid + 1;
    }
    return (Grid){group, 1 + (group.count - 1) / low, low};
}

static void display_grid(const Grid *grid, int full) {
    Count remaining = grid->group.count;
    char label[64];
    int width = snprintf(label, sizeof label, "%.15Lg", grid->group.value);
    if (width < 3) width = 3;
    if (!full && remaining > 10000) {
        printf("[%llu rows x %llu columns; use --full to print all cells]\n",
               grid->rows, grid->columns);
    } else {
        for (Count row = 0; row < grid->rows; ++row) {
            for (Count column = 0; column < grid->columns; ++column) {
                if (remaining) {
                    printf("%*s", width, label);
                    --remaining;
                } else {
                    printf("%*s", width, ".");
                }
                putchar(column + 1 == grid->columns ? '\n' : ' ');
            }
        }
    }
    printf("Count of %ss: %llu", label, grid->group.count);
    if (grid->group.remainder != 0)
        printf(" (remainder: %.15Lg)", grid->group.remainder);
    if (grid->group.remainder == 0)
        printf("\nQuotient: %llu.0\n\n", grid->group.count);
    else
        printf("\nQuotient: %.15Lg\n\n", grid->group.quotient);
}

int main(int argc, char **argv) {
    int full = argc == 2 && strcmp(argv[1], "--full") == 0;
    if (argc > 1 && !full) {
        fprintf(stderr, "Usage: %s [--full]\n", argv[0]);
        return 1;
    }

    char line[128], *end;
    printf("Please enter a number: ");
    fflush(stdout);
    if (!fgets(line, sizeof line, stdin) || (!strchr(line, '\n') && !feof(stdin))) {
        fprintf(stderr, "Error: Missing or oversized input.\n");
        return 1;
    }
    // Keep integer inputs exact even when long double has only 53 bits of precision.
    errno = 0;
    long long integer = strtoll(line, &end, 10);
    int invalid = end == line || errno == ERANGE || integer == 0;
    while (isspace((unsigned char)*end))
        ++end;

    int negative = integer < 0;
    Count magnitude = negative ? 0ULL - (Count)integer : (Count)integer;
    long double fraction = 0;
    if (strpbrk(line, ".eE")) {
        errno = 0;
        long double input = strtold(line, &end);
        invalid = end == line || errno == ERANGE || !isfinite(input) ||
                  input == 0 || input < -0x1p63L || input >= 0x1p63L;
        while (isspace((unsigned char)*end))
            ++end;
        if (!invalid) {
            negative = input < 0;
            long double whole;
            fraction = modfl(fabsl(input), &whole);
            magnitude = (Count)whole;
        }
    }
    if (invalid || *end) {
        fprintf(stderr, "Enter a finite, nonzero number in the signed 64-bit range.\n");
        return 1;
    }

    Count size = magnitude < MAX_VALUE ? magnitude : MAX_VALUE;
    Grid grids[MAX_VALUE];
    for (Count i = 1; i <= size; ++i) {
        long long value = negative ? -(long long)i : (long long)i;
        long double remainder = magnitude % i + fraction;
        grids[i - 1] = make_grid((NumberGroup){
            .value = value,
            .count = magnitude / i,
            .remainder = negative ? -remainder : remainder,
            .quotient = ((long double)magnitude + fraction) / i
        });
    }
    puts("Output:");
    for (Count i = 0; i < size; ++i)
        display_grid(&grids[i], full);

    // Read decimal places directly so 1.2 gives exactly two tenths.
    const char *digits = line + strspn(line, " \t\r\n\v\f+-");
    const char *exponent = strpbrk(digits, "eE");
    long place = exponent ? strtol(exponent + 1, NULL, 10) : 0;
    const char *point = strchr(digits, '.');
    if (point)
        place -= (digits + strcspn(digits, "eE \t\r\n\v\f")) - point - 1;
    const char *stop = digits + strspn(digits, "0123456789.");
    for (const char *p = digits; p < stop; ++p) {
        if (*p == '.') continue;
        long power = place + (stop - p - 1) - (point && point > p);
        if (power >= 0 || *p == '0') continue;
        long double unit = (negative ? -1 : 1) * powl(10, power);
        Count digit = (Count)(*p - '0');
        for (Count i = 1; i <= digit; ++i) {
            Grid grid = make_grid((NumberGroup){
                .value = i * unit,
                .count = digit / i,
                .remainder = (digit % i) * unit,
                .quotient = (long double)digit / i
            });
            display_grid(&grid, full);
        }
    }
    return 0;
}
