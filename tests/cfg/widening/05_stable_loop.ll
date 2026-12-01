define i32 @stable_loop(i1 %cond) {
entry:
  br label %header
header:
  %i = phi i32 [ 7, %entry ], [ %next, %body ]
  br i1 %cond, label %body, label %exit
body:
  %next = add i32 %i, 0
  br label %header
exit:
  ret i32 %i
}
