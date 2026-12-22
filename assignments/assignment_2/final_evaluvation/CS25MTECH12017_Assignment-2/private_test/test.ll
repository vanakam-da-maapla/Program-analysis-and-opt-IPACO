; ModuleID = 'private_test/test.c'
source_filename = "private_test/test.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @test1(i32** noundef %p1, i32** noundef %p2, i32** noundef %p3, i32** noundef %p4) #0 {
entry:
  %p1.addr = alloca i32**, align 8
  %p2.addr = alloca i32**, align 8
  %p3.addr = alloca i32**, align 8
  %p4.addr = alloca i32**, align 8
  %x = alloca i32, align 4
  %a = alloca i32*, align 8
  store i32** %p1, i32*** %p1.addr, align 8
  store i32** %p2, i32*** %p2.addr, align 8
  store i32** %p3, i32*** %p3.addr, align 8
  store i32** %p4, i32*** %p4.addr, align 8
  store i32* %x, i32** %a, align 8
  store i32** %a, i32*** %p3.addr, align 8
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @test2(i32 noundef %c) #0 {
entry:
  %c.addr = alloca i32, align 4
  %a = alloca i32, align 4
  %b = alloca i32, align 4
  %p1 = alloca i32*, align 8
  %p2 = alloca i32*, align 8
  %p3 = alloca i32*, align 8
  store i32 %c, i32* %c.addr, align 4
  store i32 1, i32* %a, align 4
  store i32 2, i32* %b, align 4
  store i32* %a, i32** %p1, align 8
  store i32* %b, i32** %p2, align 8
  store i32* %c.addr, i32** %p3, align 8
  %0 = load i32, i32* %a, align 4
  %1 = load i32, i32* %c.addr, align 4
  %cmp = icmp sgt i32 %0, %1
  br i1 %cmp, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  %2 = load i32*, i32** %p2, align 8
  store i32* %2, i32** %p1, align 8
  br label %return

if.end:                                           ; preds = %entry
  %3 = load i32, i32* %b, align 4
  %4 = load i32, i32* %c.addr, align 4
  %cmp1 = icmp sgt i32 %3, %4
  br i1 %cmp1, label %if.then2, label %if.end3

if.then2:                                         ; preds = %if.end
  %5 = load i32*, i32** %p3, align 8
  store i32* %5, i32** %p1, align 8
  br label %return

if.end3:                                          ; preds = %if.end
  %6 = load i32, i32* %a, align 4
  %7 = load i32, i32* %b, align 4
  %cmp4 = icmp sgt i32 %6, %7
  br i1 %cmp4, label %if.then5, label %if.end6

if.then5:                                         ; preds = %if.end3
  %8 = load i32, i32* %b, align 4
  %inc = add nsw i32 %8, 1
  store i32 %inc, i32* %b, align 4
  br label %return

if.end6:                                          ; preds = %if.end3
  br label %return

return:                                           ; preds = %if.end6, %if.then5, %if.then2, %if.then
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @test3() #0 {
entry:
  %x = alloca i32, align 4
  %a = alloca i32*, align 8
  %r1 = alloca i32**, align 8
  %r2 = alloca i32**, align 8
  store i32* %x, i32** %a, align 8
  store i32** %a, i32*** %r1, align 8
  %add.ptr = getelementptr inbounds i32*, i32** %a, i64 0
  store i32** %add.ptr, i32*** %r2, align 8
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local void @test4() #0 {
entry:
  %x = alloca i32, align 4
  %a = alloca i32*, align 8
  %a1 = alloca i32*, align 8
  %a2 = alloca i32*, align 8
  %a3 = alloca i32*, align 8
  %p = alloca i32**, align 8
  store i32 5, i32* %x, align 4
  store i32* %x, i32** %a, align 8
  %0 = load i32*, i32** %a, align 8
  %add.ptr = getelementptr inbounds i32, i32* %0, i64 1
  store i32* %add.ptr, i32** %a1, align 8
  %1 = load i32*, i32** %a, align 8
  %add.ptr1 = getelementptr inbounds i32, i32* %1, i64 3
  store i32* %add.ptr1, i32** %a2, align 8
  %2 = load i32*, i32** %a1, align 8
  %add.ptr2 = getelementptr inbounds i32, i32* %2, i64 2
  store i32* %add.ptr2, i32** %a3, align 8
  store i32** %a3, i32*** %p, align 8
  ret void
}

; Function Attrs: noinline nounwind optnone uwtable
define dso_local i32 @main() #0 {
entry:
  %retval = alloca i32, align 4
  store i32 0, i32* %retval, align 4
  ret i32 0
}

attributes #0 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2}
!llvm.ident = !{!3}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"uwtable", i32 1}
!2 = !{i32 7, !"frame-pointer", i32 2}
!3 = !{!"clang version 14.0.6 (https://github.com/llvm/llvm-project.git f28c006a5895fc0e329fe15fead81e37457cb1d1)"}
