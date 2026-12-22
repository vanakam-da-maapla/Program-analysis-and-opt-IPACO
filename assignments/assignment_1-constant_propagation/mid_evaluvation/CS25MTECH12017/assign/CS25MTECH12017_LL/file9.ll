; ModuleID = './assign/file9.c'
source_filename = "./assign/file9.c"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

@.str = private unnamed_addr constant [38 x i8] c"Recursive Depth %d: ~n = %d, -n = %d\0A\00", align 1
@.str.1 = private unnamed_addr constant [29 x i8] c"Starting recursion with: %d\0A\00", align 1
@.str.2 = private unnamed_addr constant [29 x i8] c"---------------------------\0A\00", align 1
@.str.3 = private unnamed_addr constant [18 x i8] c"Final Result: %d\0A\00", align 1

; Function Attrs: noinline nounwind optnone uwtable
define dso_local i32 @processValue(i32 noundef %n) #0 {
entry:
  %retval = alloca i32, align 4
  %n.addr = alloca i32, align 4
  %bitwiseInvert = alloca i32, align 4
  %absoluteNeg = alloca i32, align 4
  store i32 %n, i32* %n.addr, align 4
  %0 = load i32, i32* %n.addr, align 4
  %cmp = icmp sle i32 %0, 0
  br i1 %cmp, label %if.then, label %if.end

if.then:                                          ; preds = %entry
  store i32 1, i32* %retval, align 4
  br label %return

if.end:                                           ; preds = %entry
  %1 = load i32, i32* %n.addr, align 4
  %neg = xor i32 %1, -1
  store i32 %neg, i32* %bitwiseInvert, align 4
  %2 = load i32, i32* %n.addr, align 4
  %sub = sub nsw i32 0, %2
  store i32 %sub, i32* %absoluteNeg, align 4
  %3 = load i32, i32* %n.addr, align 4
  %4 = load i32, i32* %bitwiseInvert, align 4
  %5 = load i32, i32* %absoluteNeg, align 4
  %call = call i32 (i8*, ...) @printf(i8* noundef getelementptr inbounds ([38 x i8], [38 x i8]* @.str, i64 0, i64 0), i32 noundef %3, i32 noundef %4, i32 noundef %5)
  %6 = load i32, i32* %n.addr, align 4
  %7 = load i32, i32* %n.addr, align 4
  %dec = add nsw i32 %7, -1
  store i32 %dec, i32* %n.addr, align 4
  %call1 = call i32 @processValue(i32 noundef %dec)
  %mul = mul nsw i32 %6, %call1
  store i32 %mul, i32* %retval, align 4
  br label %return

return:                                           ; preds = %if.end, %if.then
  %8 = load i32, i32* %retval, align 4
  ret i32 %8
}

declare dso_local i32 @printf(i8* noundef, ...) #1

; Function Attrs: noinline nounwind optnone uwtable
define dso_local i32 @main() #0 {
entry:
  %retval = alloca i32, align 4
  %input = alloca i32, align 4
  %x = alloca i32, align 4
  %y = alloca i32, align 4
  %z = alloca i32, align 4
  %result = alloca i32, align 4
  store i32 0, i32* %retval, align 4
  store i32 5, i32* %input, align 4
  store i32 0, i32* %x, align 4
  %0 = load i32, i32* %input, align 4
  %1 = load i32, i32* %x, align 4
  %div = sdiv i32 %0, %1
  store i32 %div, i32* %y, align 4
  %2 = load i32, i32* %y, align 4
  store i32 %2, i32* %z, align 4
  %3 = load i32, i32* %input, align 4
  %call = call i32 (i8*, ...) @printf(i8* noundef getelementptr inbounds ([29 x i8], [29 x i8]* @.str.1, i64 0, i64 0), i32 noundef %3)
  %call1 = call i32 (i8*, ...) @printf(i8* noundef getelementptr inbounds ([29 x i8], [29 x i8]* @.str.2, i64 0, i64 0))
  %4 = load i32, i32* %input, align 4
  %call2 = call i32 @processValue(i32 noundef %4)
  store i32 %call2, i32* %result, align 4
  %call3 = call i32 (i8*, ...) @printf(i8* noundef getelementptr inbounds ([29 x i8], [29 x i8]* @.str.2, i64 0, i64 0))
  %5 = load i32, i32* %result, align 4
  %call4 = call i32 (i8*, ...) @printf(i8* noundef getelementptr inbounds ([18 x i8], [18 x i8]* @.str.3, i64 0, i64 0), i32 noundef %5)
  ret i32 0
}

attributes #0 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }

!llvm.module.flags = !{!0, !1, !2}
!llvm.ident = !{!3}

!0 = !{i32 1, !"wchar_size", i32 4}
!1 = !{i32 7, !"uwtable", i32 1}
!2 = !{i32 7, !"frame-pointer", i32 2}
!3 = !{!"clang version 14.0.6 (https://github.com/llvm/llvm-project.git f28c006a5895fc0e329fe15fead81e37457cb1d1)"}
