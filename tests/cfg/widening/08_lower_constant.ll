define i32 @lower_constant(i1 %cond) {
entry:
  br label %header
header:
  %i = phi i32 [ 10, %entry ], [ 9, %body ]
  br i1 %cond, label %body, label %exit
body:
  br label %header
exit:
  ret i32 %i
}
