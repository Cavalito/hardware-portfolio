#include <stdio.h>

int run_tests(void);
extern int tests_run;
extern int first_failed_line;

int main(void)
{
    const int failures = run_tests();
    printf("%d verificacoes, %d falhas\n", tests_run, failures);
    if (failures != 0) {
        printf("primeira falha: test_logic.c:%d\n", first_failed_line);
    }
    return failures != 0;
}
