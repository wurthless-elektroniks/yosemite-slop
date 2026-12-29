# PowerPC Mac emulation notes, primarily targeting the G3 Yosemite

This is AI slop that was shit out by Claude Opus 5.5, initially as a byproduct of generating
[the yosemite-slop branch](https://github.com/wurthless-elektroniks/mame/tree/yosemite-slop),
which emulates the Power Macintosh G3 Yosemite (Blue and White) to an extent where it can boot Mac OS 9 and
play 3D-accelerated games like Nanosaur and Unreal at almost-playable speeds on my M4 Mac Mini.

The yosemite-slop branch can't be submitted to upstream MAME because it violates all sorts
of licensing agreements, and it sucks. However the emulation notes might be useful for the
emulation development community at large (hi MAME and DingusPPC devs).

I'll have Claude update these notes as more research is done and changes are pushed.
There's still a lot of open questions and a lot hasn't been checked. I'm still focused on Classic
Mac OS as the target, Mac OS X will come later. ~~And no, I'm not going to bother with G4 support,
Altivec would require a million extensions to MAME's UML recompiler if it's to run efficiently at all.~~
([Just kidding.](ppc7400/)) Arbee is probably pulling his hair out already about this low effort garbage
and I'm not going to make his life any worse.

Stuff you can look at:
- [yosemite-board](yosemite-board.md) covers the Yosemite and Yikes! motherboard.
- [rage128/](rage128/) covers the ATI Rage 128, which was the pack-in card in the Yosemite and Yikes!.
  The AGP versions were the default card for the Sawtooth, and were integrated into the slotloading iMac G3s.
- [atirage/](atirage/) covers the pre-128 Rage devices, including the ATI Rage IIc and ATI Rage Pro in the
  G3 Gossamer and the trayloading iMacs.
- [ppc7400/](ppc7400/) covers the biggest difference between the Yosemite and the Yikes!: the PowerPC 7400 G4,
  and its fancy new AltiVec instructions.

  