; Tiberium Project: a distortion particle into C&C4's distortion pass, as its GPUParticleDistortion.fx draws one
; (ps_2_0, with fixed-function vertex processing; quads already on the screen).
;
; The texture is a normal map. Its bend (x and y, unpacked and normalised) is turned with the particle into the
; view, as C&C4's tangent frame turns it: x' = x cos - y sin, y' = x sin + y cos; times the colour's red and green
; as C&C4 takes them (2c - 1: 0.5 none, 1 the bend, 0 against it), packed as shifts (* 0.5 + 0.5), blended by the
; alpha times the map's alpha over the cleared target (127, 127: no shift). Soft particles (C&C4's high detail) fade
; where they meet the scene behind them: saturate((scene depth - particle depth) * 5 / size).
;
; t0 = (u, v, cos, sin): the normal map's place and the particle's turn
; t1 = (red shift, green shift, alpha, the particle's view depth)
; t2 = (u, v on the frame for the scene's depth, 5 / size, 1 for hard edges)
; s0 the normal map (linear, wrapped); s1 the scene's linear depth (R32F, view depth; point, clamped)

ps_2_0
def c0, 2.0, -1.0, 0.5, 0.000001
def c1, 1.0, 0.0, 0.0, 0.0
dcl t0
dcl t1
dcl t2
dcl_2d s0
dcl_2d s1

texld r0, t0, s0
texld r1, t2, s1
mad r2.xyz, r0, c0.x, c0.y
dp3 r3.x, r2, r2
max r3.x, r3.x, c0.w
rsq r3.x, r3.x
mul r2.xy, r2, r3.x
mul r4.x, r2.x, t0.z
mad r4.x, r2.y, -t0.w, r4.x
mul r4.y, r2.x, t0.w
mad r4.y, r2.y, t0.z, r4.y
mul r4.xy, r4, t1
mad r5.xy, r4, c0.z, c0.z
mov r5.z, c1.x
abs r1.x, r1.x
add r6.x, r1.x, -t1.w
mul_sat r6.x, r6.x, t2.z
max r6.x, r6.x, t2.w
mul r5.w, t1.z, r0.w
mul r5.w, r5.w, r6.x
mov oC0, r5
