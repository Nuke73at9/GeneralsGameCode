; Tiberium Project: C&C4's selection outline, drawn onto the frame (ps_2_0, with fixed-function
; vertex processing).
;
; The spread fill, drawn where no marked object is (the fill itself, point-sampled, in place of C&C4's
; stencil test: the outline goes on after the colour grade, when the stencil may be gone): where the
; spread is thicker than the cut-off the pixel is left out, which keeps a gap between the object and
; its outline; the rest is made more solid (alpha times the multiplier) and blended over the frame.
;
; t0 the frame's texture coordinates; s0 the spread fill (bilinear), s1 the fill (point)
; c0 = (cut-off, alpha multiplier, 0.5, 0)

ps_2_0
dcl t0.xy
dcl_2d s0
dcl_2d s1

texld r0, t0, s0
texld r1, t0, s1
sub r2, c0.x, r0.a
texkill r2
sub r3, c0.z, r1.a
texkill r3
mul_sat r0.a, r0.a, c0.y
mov oC0, r0
