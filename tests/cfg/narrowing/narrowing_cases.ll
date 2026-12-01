; Recover both infinite bounds from constant PHI operands.
define i32 @both_bounds(i1 %cond, i1 %choice) {
entry:
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ -1, %left ], [ 1, %right ]
  br i1 %cond, label %body, label %exit
body:
  br i1 %choice, label %left, label %right
left:
  br label %header
right:
  br label %header
exit:
  ret i32 %i
}

; Without a usable guard, wrapping arithmetic still produces TOP.
define i32 @unknown_bound(i1 %cond) {
entry:
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ %next, %body ]
  br i1 %cond, label %body, label %exit
body:
  %next = add i32 %i, 1
  br label %header
exit:
  ret i32 %i
}

; Reverse layout deliberately delays propagation by one sweep per exit block.
define i32 @reverse_layout() {
entry:
  br label %header
exit4:
  ret i32 %i
exit3:
  br label %exit4
exit2:
  br label %exit3
exit1:
  br label %exit2
header:
  %i = phi i32 [ 0, %entry ], [ %next, %body ]
  %cond = icmp slt i32 %i, 10
  br i1 %cond, label %body, label %exit1
body:
  %next = add i32 %i, 1
  br label %header
}

; Narrowing can make an initially feasible-looking exit edge impossible.
define i32 @pruned_exit(i1 %cond) {
entry:
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ 1, %back ]
  %test = icmp sgt i32 %i, 10
  br i1 %test, label %bad, label %body
body:
  br i1 %cond, label %back, label %exit
back:
  br label %header
bad:
  ret i32 %i
exit:
  ret i32 %i
}
