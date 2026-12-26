// tests/test_main.cpp
//
// Lightweight test driver running OpenTS4 M1 unit test suites with zero
// external test framework dependencies.

#include <iostream>

int run_hash_tests();
int run_dbpf_tests();
int run_stbl_tests();
int run_resourceman_tests();
int run_m3_tests();
int run_m4_tests();
int run_m5_tests();
int run_m6_tests();
int run_m7_tests();
int run_m8_tests();
int run_m9_tests();
int run_b1_b6_tests();
int run_b4_b10_tests();
int run_gfx_world_tests();

int main() {
    int failures = 0;
    failures += run_hash_tests();
    failures += run_dbpf_tests();
    failures += run_stbl_tests();
    failures += run_resourceman_tests();
    failures += run_m3_tests();
    failures += run_m4_tests();
    failures += run_m5_tests();
    failures += run_m6_tests();
    failures += run_m7_tests();
    failures += run_m8_tests();
    failures += run_m9_tests();
    failures += run_b1_b6_tests();
    failures += run_b4_b10_tests();
    failures += run_gfx_world_tests();

    if (failures == 0) {
        std::cout << "All OpenTS4 tests passed.\n";
        return 0;
    }
    std::cerr << failures << " test check(s) failed.\n";
    return 1;
}
