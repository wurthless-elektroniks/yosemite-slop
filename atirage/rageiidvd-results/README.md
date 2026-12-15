# ATI Rage II+DVD macrun test results

These are the test results from the first macrun test against a real Rage II+DVD,
although the input data comes from the Mac RAVE driver which has been told it's feeding
a Rage IIc. Uncompressed they are several gigabytes in total. I'll be surprised
if this commit goes through given how large it is.

These should be enough for a high-level test against your 3D implementation,
just to see if the outputs match. However, any mismatch means you need to
log all operations as the images are drawn, and I can't provide that because
it's way too much test data.