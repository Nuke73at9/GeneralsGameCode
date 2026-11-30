; Tiberium Project: C&C4's selection outline, its spread (ps_2_0, with fixed-function vertex processing).
;
; Four taps of the fill, each 1.5 texels away diagonally (bilinear, so each one averages four texels),
; summed and scaled: C&C4's box blur. Its colour is the fill's times the intensity over four, its
; alpha the share of the fill around the pixel.
;
; t0..t3 the four taps; s0 the fill
; c0 = (intensity / 4, intensity / 4, intensity / 4, 1 / 4)

ps_2_0
dcl t0.xy
dcl t1.xy
dcl t2.xy
dcl t3.xy
dcl_2d s0

texld r0, t0, s0
texld r1, t1, s0
texld r2, t2, s0
texld r3, t3, s0
add r0, r0, r1
add r0, r0, r2
add r0, r0, r3
mul_sat r0, r0, c0
mov oC0, r0
