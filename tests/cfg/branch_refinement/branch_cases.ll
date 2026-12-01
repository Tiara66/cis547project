define i32 @slt(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp slt i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @sle(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp sle i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @sgt(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp sgt i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @sge(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp sge i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @swapped(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp slt i32 5, %x
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @eq(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp eq i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @ne_endpoint(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp ne i32 %x, 0
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @ne_singleton(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 5, %a ], [ 5, %b ]
  %cmp = icmp ne i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @infeasible(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp slt i32 %x, 15
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @unsigned_fallback(i1 %choice) {
entry:
  br i1 %choice, label %a, label %b
a:
  br label %merge
b:
  br label %merge
merge:
  %x = phi i32 [ 0, %a ], [ 10, %b ]
  %cmp = icmp ult i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  ret i32 %x
no:
  ret i32 %x
}

define i32 @constant_branch() {
entry:
  br i1 false, label %yes, label %no
yes:
  br label %merge
no:
  br label %merge
merge:
  %x = phi i32 [ 99, %yes ], [ 7, %no ]
  ret i32 %x
}
define i32 @edge_phi(i32 %x) {
entry:
  %cmp = icmp eq i32 %x, 5
  br i1 %cmp, label %yes, label %no
yes:
  %p = phi i32 [ %x, %entry ]
  ret i32 %p
no:
  ret i32 %x
}
define i32 @same_successor(i32 %x) {
entry:
  %cmp = icmp slt i32 %x, 5
  br i1 %cmp, label %merge, label %merge
merge:
  ret i32 %x
}
