; Tiberium Project: C&C4's selection outline, its fill pass (ps_2_0, with fixed-function vertex processing).
;
; A rectangle over the frame, drawn where the stencil holds the outline's kind (Sage2OutlineClass):
; every pixel of a marked object's visible parts takes the outline's colour.
;
; c0 = the outline's colour, alpha 1

ps_2_0
mov oC0, c0
