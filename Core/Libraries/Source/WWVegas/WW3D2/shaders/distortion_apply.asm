; Tiberium Project: C&C4's distortion pass, its last step (PostFX_Distortion.fx, the medium detail: ps_2_0, with
; fixed-function vertex processing): the kept frame drawn back, each pixel from its shift away.
;   shift = target * 2 - 1 + 1/255   (C&C4: the cleared 127 comes out one step below 0)
;   colour = frame(uv + shift * 0.08)
;
; t0 the frame's coordinates; s0 the kept frame, s1 the shifts (both linear, clamped)

ps_2_0
def c0, 2.0, -1.0, 0.08, 0.0039215686
dcl t0.xy
dcl_2d s0
dcl_2d s1

texld r0, t0, s1
mad r0.xy, r0, c0.x, c0.y
add r0.xy, r0, c0.w
mad r1.xy, r0, c0.z, t0
texld r2, r1, s0
mov oC0, r2
