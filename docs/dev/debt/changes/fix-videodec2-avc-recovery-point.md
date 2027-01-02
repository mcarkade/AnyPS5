# libSceVideodec2

## add Functional

- [AVC random access at a recovery point](../../../core/libs/prx/libSceVideodec2/Export.cpp) (libSceVideodec2) - when the first picture after creation, `sceVideodec2Reset` or a flush is not an IDR picture and carries a recovery point SEI message, errors in reference marking no longer fail the decode until the next IDR picture, because the pictures they name came before the access point (ITU-T H.264 Annex D, recovery point SEI message semantics). Damaged slices still throw. The pictures ahead of the recovery point in output order are not returned; whether the console returns them, and as error frames, is not measured.
