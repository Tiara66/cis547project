define i32 @upper_constant(i1 %cond) {
entry:
  br label %header
header:
  %i = phi i32 [ 0, %entry ], [ 1, %body ]
  br i1 %cond, label %body, label %exit
body:
  br label %header
exit:
  ret i32 %i
}
