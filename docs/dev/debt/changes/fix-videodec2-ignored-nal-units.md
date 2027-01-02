# libSceVideodec2

## add Functional

- [Ignored NAL units](../../../core/libs/prx/libSceVideodec2/HevcMetadata.cpp) (libSceVideodec2) - H.264 NAL unit types 0, 13 to 20 and 22 to 31 and HEVC types 41 to 63 do not affect picture info, as ITU-T H.264 (08/2021) 7.4.1 and ITU-T H.265 (09/2023) 7.4.2.2 require or, for H.264 types 13 and 19, allow. What the console reports for a picture with such units is not measured. Closes when: measured on a PS5
