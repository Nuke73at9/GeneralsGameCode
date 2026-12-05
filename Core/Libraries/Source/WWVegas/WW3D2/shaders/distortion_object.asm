; Tiberium Project: a distortion mesh into C&C4's distortion pass, as C&C3's, Kane's Wrath's and C&C4's
; DistortingObject.fx draws one (ps_2_0, with fixed-function vertex processing; the mesh already on the screen):
; the Stealth Tank's and the Vertigo's stealth shimmer, the Ion Cannon's shock sphere.
;
; The normal map is read and unpacked (* 2 - 1), its bump scaled (x and y times BumpScale), normalised and turned
; from the mesh's tangent frame into the view (DistortingObject.fx's float3x3(-binormal, -tangent, normal): x
; against the texture's u, y against its v, z the surface's normal), each axis already times the vertex's strength
; (Kane's Wrath: 1; C&C4: 500 / (200 + its distance) times its vertex colour); packed as shifts (* 0.5 + 0.5),
; blended by the map's alpha times the vertex's opacity, over the cleared target (127, 127: no shift).
;
; t0 = (u, v) of the normal map, tiled and scrolled
; t1 = the frame's x in the view (right and up); t2 = its y; t3 = its z, and the vertex's opacity in t3.z
; c2 = (BumpScale, BumpScale, 1, 0)
; s0 the normal map (linear, wrapped)

ps_2_0
def c0, 2.0, -1.0, 0.5, 0.000001
def c1, 1.0, 0.0, 0.0, 0.0
dcl t0
dcl t1
dcl t2
dcl t3
dcl_2d s0

texld r0, t0, s0
mad r1.xyz, r0, c0.x, c0.y
mul r1.xyz, r1, c2
dp3 r2.x, r1, r1
max r2.x, r2.x, c0.w
rsq r2.x, r2.x
mul r1.xyz, r1, r2.x
mul r3.xy, t1, r1.x
mad r3.xy, t2, r1.y, r3
mad r3.xy, t3, r1.z, r3
mad r4.xy, r3, c0.z, c0.z
mov r4.z, c1.x
mul r4.w, r0.w, t3.z
mov oC0, r4
