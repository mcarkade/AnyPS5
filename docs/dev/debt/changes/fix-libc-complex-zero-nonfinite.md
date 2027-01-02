# libc

## add Functional

- [ctanh and ctan](../../../core/libs/prx/libc/src/ComplexTanh.cpp) (double and long double) and [cacosh](../../../core/libs/prx/libc/src/ComplexInverseTrig.cpp) (all three precisions) follow [C17 defect report 471](https://open-std.org/jtc1/sc22/wg14/issues/c11c17/issue0471.html) for a zero component paired with a nonfinite argument. For a purely imaginary infinity or NaN, `ctanh` keeps the real zero, as in the [FreeBSD correction](https://github.com/freebsd/freebsd-src/commit/a7b42c4b7f7ad7bd1b22ab57ed9185bdcea6f0a2). For a purely imaginary NaN, `cacosh` keeps an angle of ±π/2. Console results for these cases are unverified.
