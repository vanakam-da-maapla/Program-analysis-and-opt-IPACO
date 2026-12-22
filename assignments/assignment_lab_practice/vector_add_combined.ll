; ModuleID = 'llvm-link'
source_filename = "llvm-link"
target datalayout = "e-m:e-p270:32:32-p271:32:32-p272:64:64-i64:64-f80:128-n8:16:32:64-S128"
target triple = "x86_64-unknown-linux-gnu"

module asm ".globl _ZSt21ios_base_library_initv"

%"class.std::basic_ostream" = type { i32 (...)**, %"class.std::basic_ios" }
%"class.std::basic_ios" = type { %"class.std::ios_base", %"class.std::basic_ostream"*, i8, i8, %"class.std::basic_streambuf"*, %"class.std::ctype"*, %"class.std::num_put"*, %"class.std::num_put"* }
%"class.std::ios_base" = type { i32 (...)**, i64, i64, i32, i32, i32, %"struct.std::ios_base::_Callback_list"*, %"struct.std::ios_base::_Words", [8 x %"struct.std::ios_base::_Words"], i32, %"struct.std::ios_base::_Words"*, %"class.std::locale" }
%"struct.std::ios_base::_Callback_list" = type { %"struct.std::ios_base::_Callback_list"*, void (i32, %"class.std::ios_base"*, i32)*, i32, i32 }
%"struct.std::ios_base::_Words" = type { i8*, i64 }
%"class.std::locale" = type { %"class.std::locale::_Impl"* }
%"class.std::locale::_Impl" = type { i32, %"class.std::locale::facet"**, i64, %"class.std::locale::facet"**, i8** }
%"class.std::locale::facet" = type <{ i32 (...)**, i32, [4 x i8] }>
%"class.std::basic_streambuf" = type { i32 (...)**, i8*, i8*, i8*, i8*, i8*, i8*, %"class.std::locale" }
%"class.std::ctype" = type <{ %"class.std::locale::facet.base", [4 x i8], %struct.__locale_struct*, i8, [7 x i8], i32*, i32*, i16*, i8, [256 x i8], [256 x i8], i8, [6 x i8] }>
%"class.std::locale::facet.base" = type <{ i32 (...)**, i32 }>
%struct.__locale_struct = type { [13 x %struct.__locale_data*], i16*, i32*, i32*, [13 x i8*] }
%struct.__locale_data = type opaque
%"class.std::num_put" = type { %"class.std::locale::facet.base", [4 x i8] }
%struct.dim3 = type { i32, i32, i32 }
%struct.CUstream_st = type opaque

$_ZN4dim3C2Ejjj = comdat any

@_ZSt4cout = external dso_local global %"class.std::basic_ostream", align 8
@.str = private unnamed_addr constant [9 x i8] c"Success!\00", align 1

; Function Attrs: noinline norecurse optnone uwtable
define dso_local void @_Z24__device_stub__vectorAddPKfS0_Pfi(float* noundef %A, float* noundef %B, float* noundef %C, i32 noundef %numElements) #0 {
entry:
  %A.addr = alloca float*, align 8
  %B.addr = alloca float*, align 8
  %C.addr = alloca float*, align 8
  %numElements.addr = alloca i32, align 4
  %grid_dim = alloca %struct.dim3, align 8
  %block_dim = alloca %struct.dim3, align 8
  %shmem_size = alloca i64, align 8
  %stream = alloca i8*, align 8
  %grid_dim.coerce = alloca { i64, i32 }, align 8
  %block_dim.coerce = alloca { i64, i32 }, align 8
  store float* %A, float** %A.addr, align 8
  store float* %B, float** %B.addr, align 8
  store float* %C, float** %C.addr, align 8
  store i32 %numElements, i32* %numElements.addr, align 4
  %kernel_args = alloca i8*, i64 4, align 16
  %0 = bitcast float** %A.addr to i8*
  %1 = getelementptr i8*, i8** %kernel_args, i32 0
  store i8* %0, i8** %1, align 8
  %2 = bitcast float** %B.addr to i8*
  %3 = getelementptr i8*, i8** %kernel_args, i32 1
  store i8* %2, i8** %3, align 8
  %4 = bitcast float** %C.addr to i8*
  %5 = getelementptr i8*, i8** %kernel_args, i32 2
  store i8* %4, i8** %5, align 8
  %6 = bitcast i32* %numElements.addr to i8*
  %7 = getelementptr i8*, i8** %kernel_args, i32 3
  store i8* %6, i8** %7, align 8
  %8 = call i32 @__cudaPopCallConfiguration(%struct.dim3* %grid_dim, %struct.dim3* %block_dim, i64* %shmem_size, i8** %stream)
  %9 = load i64, i64* %shmem_size, align 8
  %10 = load i8*, i8** %stream, align 8
  %11 = bitcast { i64, i32 }* %grid_dim.coerce to i8*
  %12 = bitcast %struct.dim3* %grid_dim to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 8 %11, i8* align 8 %12, i64 12, i1 false)
  %13 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %grid_dim.coerce, i32 0, i32 0
  %14 = load i64, i64* %13, align 8
  %15 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %grid_dim.coerce, i32 0, i32 1
  %16 = load i32, i32* %15, align 8
  %17 = bitcast { i64, i32 }* %block_dim.coerce to i8*
  %18 = bitcast %struct.dim3* %block_dim to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 8 %17, i8* align 8 %18, i64 12, i1 false)
  %19 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %block_dim.coerce, i32 0, i32 0
  %20 = load i64, i64* %19, align 8
  %21 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %block_dim.coerce, i32 0, i32 1
  %22 = load i32, i32* %21, align 8
  %23 = bitcast i8* %10 to %struct.CUstream_st*
  %call = call noundef i32 @cudaLaunchKernel(i8* noundef bitcast (void (float*, float*, float*, i32)* @_Z24__device_stub__vectorAddPKfS0_Pfi to i8*), i64 %14, i32 %16, i64 %20, i32 %22, i8** noundef %kernel_args, i64 noundef %9, %struct.CUstream_st* noundef %23)
  br label %setup.end

setup.end:                                        ; preds = %entry
  ret void
}

declare dso_local i32 @__cudaPopCallConfiguration(%struct.dim3*, %struct.dim3*, i64*, i8**)

; Function Attrs: argmemonly nofree nounwind willreturn
declare void @llvm.memcpy.p0i8.p0i8.i64(i8* noalias nocapture writeonly, i8* noalias nocapture readonly, i64, i1 immarg) #1

declare dso_local i32 @cudaLaunchKernel(i8*, i64, i32, i64, i32, i8**, i64, %struct.CUstream_st*)

; Function Attrs: mustprogress noinline norecurse optnone uwtable
define dso_local noundef i32 @main() #2 {
entry:
  %retval = alloca i32, align 4
  %numElements = alloca i32, align 4
  %size = alloca i64, align 8
  %h_A = alloca float*, align 8
  %h_B = alloca float*, align 8
  %h_C = alloca float*, align 8
  %i = alloca i32, align 4
  %d_A = alloca float*, align 8
  %d_B = alloca float*, align 8
  %d_C = alloca float*, align 8
  %threadsPerBlock = alloca i32, align 4
  %blocksPerGrid = alloca i32, align 4
  %agg.tmp = alloca %struct.dim3, align 4
  %agg.tmp10 = alloca %struct.dim3, align 4
  %agg.tmp.coerce = alloca { i64, i32 }, align 4
  %agg.tmp10.coerce = alloca { i64, i32 }, align 4
  store i32 0, i32* %retval, align 4
  store i32 256, i32* %numElements, align 4
  %0 = load i32, i32* %numElements, align 4
  %conv = sext i32 %0 to i64
  %mul = mul i64 %conv, 4
  store i64 %mul, i64* %size, align 8
  %1 = load i64, i64* %size, align 8
  %call = call noalias i8* @malloc(i64 noundef %1) #8
  %2 = bitcast i8* %call to float*
  store float* %2, float** %h_A, align 8
  %3 = load i64, i64* %size, align 8
  %call1 = call noalias i8* @malloc(i64 noundef %3) #8
  %4 = bitcast i8* %call1 to float*
  store float* %4, float** %h_B, align 8
  %5 = load i64, i64* %size, align 8
  %call2 = call noalias i8* @malloc(i64 noundef %5) #8
  %6 = bitcast i8* %call2 to float*
  store float* %6, float** %h_C, align 8
  store i32 0, i32* %i, align 4
  br label %for.cond

for.cond:                                         ; preds = %for.inc, %entry
  %7 = load i32, i32* %i, align 4
  %8 = load i32, i32* %numElements, align 4
  %cmp = icmp slt i32 %7, %8
  br i1 %cmp, label %for.body, label %for.end

for.body:                                         ; preds = %for.cond
  %9 = load float*, float** %h_A, align 8
  %10 = load i32, i32* %i, align 4
  %idxprom = sext i32 %10 to i64
  %arrayidx = getelementptr inbounds float, float* %9, i64 %idxprom
  store float 1.000000e+00, float* %arrayidx, align 4
  %11 = load float*, float** %h_B, align 8
  %12 = load i32, i32* %i, align 4
  %idxprom3 = sext i32 %12 to i64
  %arrayidx4 = getelementptr inbounds float, float* %11, i64 %idxprom3
  store float 2.000000e+00, float* %arrayidx4, align 4
  br label %for.inc

for.inc:                                          ; preds = %for.body
  %13 = load i32, i32* %i, align 4
  %inc = add nsw i32 %13, 1
  store i32 %inc, i32* %i, align 4
  br label %for.cond, !llvm.loop !9

for.end:                                          ; preds = %for.cond
  %14 = bitcast float** %d_A to i8**
  %15 = load i64, i64* %size, align 8
  %call5 = call i32 @cudaMalloc(i8** noundef %14, i64 noundef %15)
  %16 = bitcast float** %d_B to i8**
  %17 = load i64, i64* %size, align 8
  %call6 = call i32 @cudaMalloc(i8** noundef %16, i64 noundef %17)
  %18 = bitcast float** %d_C to i8**
  %19 = load i64, i64* %size, align 8
  %call7 = call i32 @cudaMalloc(i8** noundef %18, i64 noundef %19)
  %20 = load float*, float** %d_A, align 8
  %21 = bitcast float* %20 to i8*
  %22 = load float*, float** %h_A, align 8
  %23 = bitcast float* %22 to i8*
  %24 = load i64, i64* %size, align 8
  %call8 = call i32 @cudaMemcpy(i8* noundef %21, i8* noundef %23, i64 noundef %24, i32 noundef 1)
  %25 = load float*, float** %d_B, align 8
  %26 = bitcast float* %25 to i8*
  %27 = load float*, float** %h_B, align 8
  %28 = bitcast float* %27 to i8*
  %29 = load i64, i64* %size, align 8
  %call9 = call i32 @cudaMemcpy(i8* noundef %26, i8* noundef %28, i64 noundef %29, i32 noundef 1)
  store i32 256, i32* %threadsPerBlock, align 4
  %30 = load i32, i32* %numElements, align 4
  %31 = load i32, i32* %threadsPerBlock, align 4
  %add = add nsw i32 %30, %31
  %sub = sub nsw i32 %add, 1
  %32 = load i32, i32* %threadsPerBlock, align 4
  %div = sdiv i32 %sub, %32
  store i32 %div, i32* %blocksPerGrid, align 4
  call void @_ZN4dim3C2Ejjj(%struct.dim3* noundef nonnull align 4 dereferenceable(12) %agg.tmp, i32 noundef 1, i32 noundef 1, i32 noundef 1)
  %33 = load i32, i32* %numElements, align 4
  call void @_ZN4dim3C2Ejjj(%struct.dim3* noundef nonnull align 4 dereferenceable(12) %agg.tmp10, i32 noundef %33, i32 noundef 1, i32 noundef 1)
  %34 = bitcast { i64, i32 }* %agg.tmp.coerce to i8*
  %35 = bitcast %struct.dim3* %agg.tmp to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %34, i8* align 4 %35, i64 12, i1 false)
  %36 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %agg.tmp.coerce, i32 0, i32 0
  %37 = load i64, i64* %36, align 4
  %38 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %agg.tmp.coerce, i32 0, i32 1
  %39 = load i32, i32* %38, align 4
  %40 = bitcast { i64, i32 }* %agg.tmp10.coerce to i8*
  %41 = bitcast %struct.dim3* %agg.tmp10 to i8*
  call void @llvm.memcpy.p0i8.p0i8.i64(i8* align 4 %40, i8* align 4 %41, i64 12, i1 false)
  %42 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %agg.tmp10.coerce, i32 0, i32 0
  %43 = load i64, i64* %42, align 4
  %44 = getelementptr inbounds { i64, i32 }, { i64, i32 }* %agg.tmp10.coerce, i32 0, i32 1
  %45 = load i32, i32* %44, align 4
  %call11 = call i32 @__cudaPushCallConfiguration(i64 %37, i32 %39, i64 %43, i32 %45, i64 noundef 0, i8* noundef null)
  %tobool = icmp ne i32 %call11, 0
  br i1 %tobool, label %kcall.end, label %kcall.configok

kcall.configok:                                   ; preds = %for.end
  %46 = load float*, float** %d_A, align 8
  %47 = load float*, float** %d_B, align 8
  %48 = load float*, float** %d_C, align 8
  %49 = load i32, i32* %numElements, align 4
  call void @_Z24__device_stub__vectorAddPKfS0_Pfi(float* noundef %46, float* noundef %47, float* noundef %48, i32 noundef %49)
  br label %kcall.end

kcall.end:                                        ; preds = %kcall.configok, %for.end
  %50 = load float*, float** %h_C, align 8
  %51 = bitcast float* %50 to i8*
  %52 = load float*, float** %d_C, align 8
  %53 = bitcast float* %52 to i8*
  %54 = load i64, i64* %size, align 8
  %call12 = call i32 @cudaMemcpy(i8* noundef %51, i8* noundef %53, i64 noundef %54, i32 noundef 2)
  %55 = load float*, float** %h_C, align 8
  %arrayidx13 = getelementptr inbounds float, float* %55, i64 0
  %56 = load float, float* %arrayidx13, align 4
  %cmp14 = fcmp oeq float %56, 3.000000e+00
  br i1 %cmp14, label %if.then, label %if.end

if.then:                                          ; preds = %kcall.end
  %call15 = call noundef nonnull align 8 dereferenceable(8) %"class.std::basic_ostream"* @_ZStlsISt11char_traitsIcEERSt13basic_ostreamIcT_ES5_PKc(%"class.std::basic_ostream"* noundef nonnull align 8 dereferenceable(8) @_ZSt4cout, i8* noundef getelementptr inbounds ([9 x i8], [9 x i8]* @.str, i64 0, i64 0))
  %call16 = call noundef nonnull align 8 dereferenceable(8) %"class.std::basic_ostream"* @_ZNSolsEPFRSoS_E(%"class.std::basic_ostream"* noundef nonnull align 8 dereferenceable(8) %call15, %"class.std::basic_ostream"* (%"class.std::basic_ostream"*)* noundef @_ZSt4endlIcSt11char_traitsIcEERSt13basic_ostreamIT_T0_ES6_)
  br label %if.end

if.end:                                           ; preds = %if.then, %kcall.end
  %57 = load float*, float** %d_A, align 8
  %58 = bitcast float* %57 to i8*
  %call17 = call i32 @cudaFree(i8* noundef %58)
  %59 = load float*, float** %d_B, align 8
  %60 = bitcast float* %59 to i8*
  %call18 = call i32 @cudaFree(i8* noundef %60)
  %61 = load float*, float** %d_C, align 8
  %62 = bitcast float* %61 to i8*
  %call19 = call i32 @cudaFree(i8* noundef %62)
  %63 = load float*, float** %h_A, align 8
  %64 = bitcast float* %63 to i8*
  call void @free(i8* noundef %64) #8
  %65 = load float*, float** %h_B, align 8
  %66 = bitcast float* %65 to i8*
  call void @free(i8* noundef %66) #8
  %67 = load float*, float** %h_C, align 8
  %68 = bitcast float* %67 to i8*
  call void @free(i8* noundef %68) #8
  ret i32 0
}

; Function Attrs: nounwind
declare dso_local noalias i8* @malloc(i64 noundef) #3

declare dso_local i32 @cudaMalloc(i8** noundef, i64 noundef) #4

declare dso_local i32 @cudaMemcpy(i8* noundef, i8* noundef, i64 noundef, i32 noundef) #4

; Function Attrs: noinline nounwind optnone uwtable
define linkonce_odr dso_local void @_ZN4dim3C2Ejjj(%struct.dim3* noundef nonnull align 4 dereferenceable(12) %this, i32 noundef %vx, i32 noundef %vy, i32 noundef %vz) unnamed_addr #5 comdat align 2 {
entry:
  %this.addr = alloca %struct.dim3*, align 8
  %vx.addr = alloca i32, align 4
  %vy.addr = alloca i32, align 4
  %vz.addr = alloca i32, align 4
  store %struct.dim3* %this, %struct.dim3** %this.addr, align 8
  store i32 %vx, i32* %vx.addr, align 4
  store i32 %vy, i32* %vy.addr, align 4
  store i32 %vz, i32* %vz.addr, align 4
  %this1 = load %struct.dim3*, %struct.dim3** %this.addr, align 8
  %x = getelementptr inbounds %struct.dim3, %struct.dim3* %this1, i32 0, i32 0
  %0 = load i32, i32* %vx.addr, align 4
  store i32 %0, i32* %x, align 4
  %y = getelementptr inbounds %struct.dim3, %struct.dim3* %this1, i32 0, i32 1
  %1 = load i32, i32* %vy.addr, align 4
  store i32 %1, i32* %y, align 4
  %z = getelementptr inbounds %struct.dim3, %struct.dim3* %this1, i32 0, i32 2
  %2 = load i32, i32* %vz.addr, align 4
  store i32 %2, i32* %z, align 4
  ret void
}

declare dso_local i32 @__cudaPushCallConfiguration(i64, i32, i64, i32, i64 noundef, i8* noundef) #4

declare dso_local noundef nonnull align 8 dereferenceable(8) %"class.std::basic_ostream"* @_ZStlsISt11char_traitsIcEERSt13basic_ostreamIcT_ES5_PKc(%"class.std::basic_ostream"* noundef nonnull align 8 dereferenceable(8), i8* noundef) #4

declare dso_local noundef nonnull align 8 dereferenceable(8) %"class.std::basic_ostream"* @_ZSt4endlIcSt11char_traitsIcEERSt13basic_ostreamIT_T0_ES6_(%"class.std::basic_ostream"* noundef nonnull align 8 dereferenceable(8)) #4

declare dso_local noundef nonnull align 8 dereferenceable(8) %"class.std::basic_ostream"* @_ZNSolsEPFRSoS_E(%"class.std::basic_ostream"* noundef nonnull align 8 dereferenceable(8), %"class.std::basic_ostream"* (%"class.std::basic_ostream"*)* noundef) #4

declare dso_local i32 @cudaFree(i8* noundef) #4

; Function Attrs: nounwind
declare dso_local void @free(i8* noundef) #3

; Function Attrs: convergent mustprogress noinline norecurse nounwind optnone
define dso_local void @_Z9vectorAddPKfS0_Pfi(float* noundef %A, float* noundef %B, float* noundef %C, i32 noundef %numElements) #6 {
entry:
  %A.addr = alloca float*, align 8
  %B.addr = alloca float*, align 8
  %C.addr = alloca float*, align 8
  %numElements.addr = alloca i32, align 4
  store float* %A, float** %A.addr, align 8
  store float* %B, float** %B.addr, align 8
  store float* %C, float** %C.addr, align 8
  store i32 %numElements, i32* %numElements.addr, align 4
  %0 = load float*, float** %A.addr, align 8
  %1 = call i32 @llvm.nvvm.read.ptx.sreg.tid.x() #8
  %idxprom = zext i32 %1 to i64
  %arrayidx = getelementptr inbounds float, float* %0, i64 %idxprom
  %2 = load float, float* %arrayidx, align 4
  %3 = load float*, float** %B.addr, align 8
  %4 = call i32 @llvm.nvvm.read.ptx.sreg.tid.x() #8
  %idxprom2 = zext i32 %4 to i64
  %arrayidx3 = getelementptr inbounds float, float* %3, i64 %idxprom2
  %5 = load float, float* %arrayidx3, align 4
  %add = fadd contract float %2, %5
  %6 = load float*, float** %C.addr, align 8
  %7 = call i32 @llvm.nvvm.read.ptx.sreg.tid.x() #8
  %idxprom5 = zext i32 %7 to i64
  %arrayidx6 = getelementptr inbounds float, float* %6, i64 %idxprom5
  store float %add, float* %arrayidx6, align 4
  ret void
}

; Function Attrs: nounwind readnone speculatable
declare i32 @llvm.nvvm.read.ptx.sreg.tid.x() #7

attributes #0 = { noinline norecurse optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #1 = { argmemonly nofree nounwind willreturn }
attributes #2 = { mustprogress noinline norecurse optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #3 = { nounwind "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #4 = { "frame-pointer"="all" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #5 = { noinline nounwind optnone uwtable "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="x86-64" "target-features"="+cx8,+fxsr,+mmx,+sse,+sse2,+x87" "tune-cpu"="generic" }
attributes #6 = { convergent mustprogress noinline norecurse nounwind optnone "frame-pointer"="all" "min-legal-vector-width"="0" "no-trapping-math"="true" "stack-protector-buffer-size"="8" "target-cpu"="sm_35" "target-features"="+ptx75,+sm_35" }
attributes #7 = { nounwind readnone speculatable }
attributes #8 = { nounwind }

!llvm.ident = !{!0, !0, !1}
!llvm.module.flags = !{!2, !3, !4, !5, !6}
!nvvm.annotations = !{!7}
!nvvmir.version = !{!8}

!0 = !{!"clang version 14.0.6 (https://github.com/llvm/llvm-project.git f28c006a5895fc0e329fe15fead81e37457cb1d1)"}
!1 = !{!"clang version 3.8.0 (tags/RELEASE_380/final)"}
!2 = !{i32 2, !"SDK Version", [2 x i32] [i32 11, i32 5]}
!3 = !{i32 1, !"wchar_size", i32 4}
!4 = !{i32 7, !"uwtable", i32 1}
!5 = !{i32 7, !"frame-pointer", i32 2}
!6 = !{i32 4, !"nvvm-reflect-ftz", i32 0}
!7 = !{void (float*, float*, float*, i32)* @_Z9vectorAddPKfS0_Pfi, !"kernel", i32 1}
!8 = !{i32 2, i32 0}
!9 = distinct !{!9, !10}
!10 = !{!"llvm.loop.mustprogress"}
