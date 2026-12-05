; Tiberium Project: C&C4's shroud distortion, into its distortion pass (ShroudEffect.fx, ShroudDistortion; ps_2_0,
; with fixed-function vertex processing).
;
; Each pixel's ground place from the scene's depth, as the shroud's own pass finds it; where the blurred shroud is
; part-way (0.22 to 0.95: the edges of what is seen, and fogged ground) three layers of C&C4's filtered noise,
; drifting, become the shifts, eased back to none as the shroud clears (smoothstep(0, 0.9, shroud)):
;   noise = (n1 + n2 + n3) * 0.33 * 0.5 + 0.25
;   shift = lerp(noise, 0.5, smoothstep(0, 0.9, shroud)), opaque; none elsewhere
;
; t0 the frame's texture coordinates (the depth buffer); t1 the pixel's x and y in normalised device coordinates
; s0 the depth buffer (INTZ, point); s1 the blurred shroud (linear, clamped); s2 the noise (point, wrapped)
; c0, c1, c3 the inverse of the view and projection, by column; c4 = (depth scale, depth bias)
; c5 = (shroud u scale, v scale, v offset, u offset): uv = world.xy * c5.xy + c5.wz
; c6, c7, c8 = the noise layers' (u scale, v scale, v offset, u offset): 24, 24 drifting (+0.025, +0.0125) and
;   (-0.025, +0.0125) a second; 30, 15 drifting (-0.005, -0.01)
; c9 = (0.33, 0.5, 0.25, 1 / 0.9); c10 = (-2, 3, 0.5, 0.22); c11 = (0.95, 1, 0, 0)

ps_2_0
dcl t0.xy
dcl t1.xy
dcl_2d s0
dcl_2d s1
dcl_2d s2

texld r0, t0, s0
mad r1.z, r0.x, c4.x, c4.y
mov r1.xy, t1
mov r1.w, c11.y
dp4 r2.x, r1, c0
dp4 r2.y, r1, c1
dp4 r2.w, r1, c3
rcp r2.w, r2.w
mul r2.xy, r2, r2.w
mad r3.xy, r2, c5, c5.wzyx
mad r4.xy, r3, c6, c6.wzyx
mad r5.xy, r3, c7, c7.wzyx
mad r6.xy, r3, c8, c8.wzyx
texld r7, r3, s1
texld r4, r4, s2
texld r5, r5, s2
texld r6, r6, s2
add r8.xy, r4, r5
add r8.xy, r8, r6
mul r8.xy, r8, c9.x
mad r8.xy, r8, c9.y, c9.z
mul_sat r9.x, r7.x, c9.w
mul r9.y, r9.x, r9.x
mad r9.z, r9.x, c10.x, c10.y
mul r9.x, r9.y, r9.z
lrp r10.xy, r9.x, c10.z, r8
add r11.x, r7.x, -c10.w
add r11.y, c11.x, -r7.x
cmp r11.xy, r11, c11.y, c11.z
mul r10.w, r11.x, r11.y
mov r10.z, c11.y
mov oC0, r10
