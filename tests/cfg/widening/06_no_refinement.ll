define i32 @no_refinement() {
entry:
  %x = add i32 2, 3
  %cond = icmp slt i32 %x, 10
  br i1 %cond, label %left, label %right
left:
  %a = add i32 %x, 1
  ret i32 %a
right:
  %b = add i32 %x, 2
  ret i32 %b
}
