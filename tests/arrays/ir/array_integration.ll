; Direct IR inputs keep nonconstant operations visible to the analyzer.
target datalayout = "e-p:64:64"
define i8 @range_safe(i8 %input) {
entry:
  %a = alloca [256 x i8]
  %index = zext i8 %input to i64
  %p = getelementptr [256 x i8], [256 x i8]* %a, i64 0, i64 %index
  %x = load i8, i8* %p
  ret i8 %x
}
define i8 @range_partial(i8 %input) {
entry:
  %a = alloca [128 x i8]
  %index = zext i8 %input to i64
  %p = getelementptr [128 x i8], [128 x i8]* %a, i64 0, i64 %index
  %x = load i8, i8* %p
  ret i8 %x
}
define i32 @cross_block() {
entry:
  %a = alloca [4 x i32]
  %i = add nsw i64 1, 2
  br label %access
access:
  %p = getelementptr [4 x i32], [4 x i32]* %a, i64 0, i64 %i
  %x = load i32, i32* %p
  ret i32 %x
}
define void @unreachable_access() {
entry:
  ret void
dead:
  %a = alloca [4 x i32]
  %p = getelementptr [4 x i32], [4 x i32]* %a, i64 0, i64 4
  store i32 1, i32* %p
  ret void
}
define void @one_past_pointer() {
entry:
  %a = alloca [4 x i32]
  %p = getelementptr [4 x i32], [4 x i32]* %a, i64 0, i64 4
  ret void
}
define i64 @wide_access() {
entry:
  %a = alloca [16 x i8]
  %p = getelementptr [16 x i8], [16 x i8]* %a, i64 0, i64 14
  %q = bitcast i8* %p to i64*
  %v = load i64, i64* %q, align 1
  ret i64 %v
}
define i32 @overflow_index() {
entry:
  %a = alloca [4 x i32]
  %bad = add nsw i32 2147483647, 1
  %index = sext i32 %bad to i64
  %p = getelementptr [4 x i32], [4 x i32]* %a, i64 0, i64 %index
  %x = load i32, i32* %p
  ret i32 %x
}
define void @cycle_fallback() {
entry:
  %a = alloca [4 x i32]
  br label %loop
loop:
  %i = phi i64 [0, %entry], [%next, %loop]
  %p = getelementptr [4 x i32], [4 x i32]* %a, i64 0, i64 %i
  store i32 0, i32* %p
  %next = add nsw i64 %i, 1
  %more = icmp slt i64 %next, 4
  br i1 %more, label %loop, label %exit
exit:
  ret void
}
