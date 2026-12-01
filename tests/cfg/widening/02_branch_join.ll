define i32 @branch_join(i1 %cond) {
entry:
  br i1 %cond, label %left, label %right
left:
  %a = add i32 1, 1
  br label %merge
right:
  %b = add i32 2, 3
  br label %merge
merge:
  %x = phi i32 [ %a, %left ], [ %b, %right ]
  %y = add i32 %x, 1
  ret i32 %y
}
