/** @file @brief Distinguishes between the live Fontconfig cache and the actually lost FcPattern under LSan. */
#include <fontconfig/fontconfig.h>
#include <stdio.h>
#include <string.h>

/** @brief The reachable owner mimics the Pango live font cache; does not suppress LSan reports. */
static FcPattern *retained_pattern;

/**
 * @brief Creates a template without global Fontconfig initialization and checks its lifetime.
 * @param mode The retain, release or leak string; borrowed at call time, not NULL.
 * @return Zero on success, one on failure; leak intentionally loses ownership to control LSan.
 */
static int probe_pattern(const char *mode)
{
    FcPattern *pattern = FcPatternCreate();
    if (!pattern || !FcPatternAddString(pattern, FC_FAMILY, (const FcChar8 *)"DejaVu Sans"))
    {
        FcPatternDestroy(pattern);
        return 1;
    }

    if (strcmp(mode, "retain") == 0)
    {
        retained_pattern = pattern;
    }
    else if (strcmp(mode, "release") == 0)
    {
        FcPatternDestroy(pattern);
    }
    /* In leak the reference is intentionally not kept: a successful diagnostic must find the leak. */
    return 0;
}

/**
 * @brief Runs one Fontconfig link visibility control script.
 * @param argc The number of arguments; exactly one custom argument is required.
 * @param argv Borrowing OS strings; argv[1] equals retain, release or leak.
 * @return Zero on success, 1 on failure, 2 on incorrect CLI; LSan changes code on leakage.
 */
int main(int argc, char **argv)
{
    int result;
    if (argc != 2 || (strcmp(argv[1], "retain") != 0 && strcmp(argv[1], "release") != 0 &&
                      strcmp(argv[1], "leak") != 0))
    {
        return 2;
    }

    result = probe_pattern(argv[1]);
    printf("Fontconfig lifetime: %s, retained: %s\n", argv[1], retained_pattern ? "yes" : "no");
    return result;
}
