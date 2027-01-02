# libSceVideodec2

## add Functional

- [HEVC random access skipped leading pictures](../../../core/libs/prx/libSceVideodec2/Export.cpp) (libSceVideodec2) - RASL pictures of a CRA picture that is the first after creation, `sceVideodec2Reset`, a flush or an end of sequence, and those of a BLA picture, are dropped before libavcodec sees them, because ITU-T H.265 8.1.3 does not output them and they can refer to pictures that are not available. Their parameter sets are kept for the next picture, and `sceVideodec2Decode` returns 0 with no picture for them. What the console returns for such a unit is not measured.
