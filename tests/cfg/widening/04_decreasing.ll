define i32 @decreasing() {
entry:
  br label %header
header:
  %i = phi i32 [ 10, %entry ], [ %next, %body ]
  %cond = icmp sgt i32 %i, 0
  br i1 %cond, label %body, label %exit
body:
  %next = sub i32 %i, 1
  br label %header
exit:
  ret i32 %i
}
