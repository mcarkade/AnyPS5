# libSceFont

## change Which characters are strong

- [sceFontCreateString](../../../core/libs/prx/libSceFont/src/Text.cpp) - Native rendering of nonempty strings and the exact Unicode version used for direction are unverified. The [firmware 13.42 harness](https://github.com/boykopovar/AnyPS5/pull/10021#issuecomment-6390331219) observed the form before a later glyph failure. Only empty text completed. Default form uses the first strong character outside isolates according to the bundled ICU tables. An isolate with no PDI stays open to the end of the text, across LF, CR, U+0085 and U+2029, as [measured on a PS5 with firmware 13.60](https://github.com/boykopovar/AnyPS5/pull/35472#issuecomment-8316090397).
