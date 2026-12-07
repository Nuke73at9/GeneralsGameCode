; Tiberium Project: C&C4's shroud, drawn over the finished scene as its ShroudEffect.fx does
; (ShroudFinalTechnique; ps_2_0, with fixed-function vertex processing).
;
; Each pixel's world position comes from the scene's depth buffer (C&C4 reads its depth texture the
; same way); there the blurred shroud gives how much is hidden: from 0.95 on nothing is drawn, below
; it a dark veil of two drifting cloud textures, opaque where nothing has been seen
; (smoothstep(0.95, 0, shroud)). Past the playable area the veil turns to black over the map's
; border, as C&C4's CalcMapBorderFactor does: a step to 0.6 at the edge, black at the border's end.
;
; t0 the frame's texture coordinates (the depth buffer); t1 the pixel's x and y in the view's
; normalised device coordinates
; s0 the depth buffer (INTZ, point); s1 the blurred shroud (linear, clamped); s2, s3 the clouds
; (point, wrapped)
; c0, c1, c3 the inverse of the view and projection, by column (world = (ndc, 1) . M; w in c3)
; c4 = (depth scale, depth bias) to the device's z: z = depth * c4.x + c4.y
; c5 = (shroud u scale, v scale, v offset, u offset): uv = world.xy * c5.xy + c5.wz
; c6, c7 = (tiling, tiling, 0, -offset) of cloud A and B: uv * c.xy + c.wz
; c8, c9 = cloud A's and B's colour times their brightness
; c10 = the border's curve by axis (a.x, a.y, b.y, b.x): fade = (a * p + b) * p + c11.x
; c11 = (0.4 the border's inner fade, 1, -1 / 0.95, 0)
; c12 = (3, -2, 0, 0)
; (Tiberium Project @feature 10.25) a C&C4 map is an octagon: its border fade also runs along the two diagonals
; (CalcMapBorderFactor's OctAltCoordTransform and MapBorderOctBoundary.zw), the corners cut at 45 degrees:
; c13 = (cos, sin, cos, -sin) and c14 = (tx, ty, 0, 0): the position turned about the playable area's middle,
; q = (x cos - y sin + tx, x sin + y cos + ty); c15 = the curve along both (a, a, b, b); all 0 for a square map
; (the diagonals' fade then 0.4, which changes nothing)
; (Tiberium Project @feature 10.23) with ground drawn past the map's edge, a fade out from each side on its own, to
; where that ground reaches (C&C4's curve runs across the whole map, so it cannot reach past half of it): f = 0.4 + k d,
; d how far past the nearer side, k = 0.6 / the reach; c16 = (-k, -k, 0, 0), c17 = (k, k, 0.4 - k h, 0.4 - k w), the
; axes' c10 then 0; with no such ground c16 = 0 and c17 = (0, 0, 0.4, 0.4), which changes nothing
; (Tiberium Project @bugfix an offset is read through .wzyx, not .zwzw: ps_2_0 takes only .xyzw, the replicates,
; .yzxw, .zxyw and .wzyx, and Direct3D 9 refuses the shader otherwise; DXVK had let it through)

ps_2_0
dcl t0.xy
dcl t1.xy
dcl_2d s0
dcl_2d s1
dcl_2d s2
dcl_2d s3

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
texld r4, r3, s1
mad r5.xy, r3, c6, c6.wzyx
mad r6.xy, r3, c7, c7.wzyx
texld r5, r5, s2
texld r6, r6, s3
mul r7.xyz, c8, r5.x
mad r7.xyz, c9, r6.x, r7
mad_sat r8.x, r4.x, c11.z, c11.y
mul r8.y, r8.x, r8.x
mad r8.z, r8.x, c12.y, c12.x
mul r7.w, r8.y, r8.z
mad r9.xy, r2, c10, c10.wzyx
mad r9.xy, r9, r2, c11.x
max r9.x, r9.x, r9.y
mad r12.xy, r2, c16, c11.x
mad r13.xy, r2, c17, c17.wzyx
max r12.xy, r12, r13
max r12.x, r12.x, r12.y
max r9.x, r9.x, r12.x
mov r10.xy, c14
mad r10.xy, r2.x, c13, r10
mad r10.xy, r2.y, c13.wzyx, r10
mad r11.xy, r10, c15, c15.wzyx
mad r11.xy, r11, r10, c11.x
max r11.x, r11.x, r11.y
max r9.x, r9.x, r11.x
min r9.x, r9.x, c11.y
add r9.y, c11.y, -r9.x
add r9.z, c11.x, -r9.x
cmp r9.w, r9.z, c11.y, r9.y
mul r7.xyz, r7, r9.w
lrp r7.w, r9.w, r7.w, c11.y
mov oC0, r7
