; Tiberium Project: a distortion laser into C&C4's distortion pass, as C&C3's and C&C4's LaserDistortion.fx draws
; one (ps_2_0, with fixed-function vertex processing; the beam already on the screen).
;
; Both textures are read as normal maps, unpacked (* 2 - 1) and summed, the sum normalised and turned from the
; beam's own frame into the view: its x along the first texture's u across the beam, its y against its v (towards
; the target: v falls from the muzzle to the target), its z the beam's facing; packed as shifts (* 0.5 + 0.5),
; blended by the two textures' alphas multiplied, over the cleared target (127, 127: no shift).
;
; t0 = (u, v) of the first texture; t1 = (u, v) of the second
; t2 = the beam's x in the view (across it: right and up); t3 = its y (along it); t4 = its z (its facing)
; s0 the first texture, s1 the second (linear, wrapped)

ps_2_0
def c0, 2.0, -1.0, 0.5, 0.000001
def c1, 1.0, 0.0, 0.0, 0.0
dcl t0
dcl t1
dcl t2
dcl t3
dcl t4
dcl_2d s0
dcl_2d s1

texld r0, t0, s0
texld r1, t1, s1
mad r2.xyz, r0, c0.x, c0.y
mad r3.xyz, r1, c0.x, c0.y
add r2.xyz, r2, r3
dp3 r3.x, r2, r2
max r3.x, r3.x, c0.w
rsq r3.x, r3.x
mul r2.xyz, r2, r3.x
mul r4.xy, t2, r2.x
mad r4.xy, t3, r2.y, r4
mad r4.xy, t4, r2.z, r4
mad r5.xy, r4, c0.z, c0.z
mov r5.z, c1.x
mul r5.w, r0.w, r1.w
mov oC0, r5
