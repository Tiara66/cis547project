define i32 @straight() {
entry:
  %x = add i32 1, 2
  %y = add i32 %x, 5
  ret i32 %y
}
