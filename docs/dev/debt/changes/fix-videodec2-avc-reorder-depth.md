# libSceVideodec2

## add Functional

- [AVC output delay without `bitstream_restriction_flag`](../../../core/libs/prx/libSceVideodec2/Export.cpp) (libSceVideodec2) - from the first B slice on, pictures wait for the reorder depth ITU-T H.264 E.2.1 infers, MaxDpbFrames, capped at 15 by FFmpeg. Before a B slice the decoder keeps FFmpeg's smaller guess, so the pictures of a stream of I and P slices still come out at once; E.2.1 would delay them as well. Pictures are therefore still lost where P slices alone are coded out of output order, or where the picture order count advances by 1 per frame and two P pictures precede the first B slice. How long the console holds pictures is not measured.
