; Run after building the plugin:
; opt-14 -load-pass-plugin=build/ArrayBoundsPass.so -passes=interval-ranges -disable-output tests/interval_straight_line.ll
define i32 @ranges(i8 %input) {
  %x = zext i8 %input to i32         ; [0, 255]
  %y = add i32 %x, 2                ; [2, 257]
  %z = sub i32 5, %y                ; [-252, 3]
  %w = mul i32 %z, -2               ; [-6, 504]
  ret i32 %w
}

define i64 @limits() {
  %wide = mul i64 -9223372036854775808, -9223372036854775808
  %next = add i64 %wide, 1
  ret i64 %next
}
