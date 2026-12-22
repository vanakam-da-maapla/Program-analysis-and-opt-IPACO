#include <stdio.h>


void test1(int **p1, int **p2, int **p3, int **p4){

  int x;
  int *a = &x;
  p3 = &a;


/*
This testcase checks the each function arg may alias but 
if one of the pointer arg (say p3) is pointed to other location in 
function body, the remaining fun argument pointers should be alias
except the p3.

ANS:
p1 -> {p2, p4}
p2 -> {p1, p4}
p3 -> {a}
p4 -> {p1, p2}
a -> {p3}

*/

}

void test2(int c){

    int a=1, b=2;
    int *p1 = &a, *p2=&b, *p3=&c;
    if(a>c) {p1=p2; return;}
    if(b>c) {p1=p3; return;}
    if(a>b) {b++; return;}

    return;

    /*
    This testcase checks for may alias by merging info at 
    all the different exit blocks of the CFG.

    ANS:
    p1 -> {p2, p3}
    p2 -> {p1}
    p3 -> {p1}

    */
}

void test3(){
  int x;
  int *a = &x;
  int **r1 = &a;
  int **r2 = &a + 0;

  /* 
  This testcase checks two pointers alias even after
  the pointer arithmatic with same location.

  ANS:
  a -> {r1, r2}
  r1 -> {a, r2}
  r2 -> {a, r1}

  */

}

void test4(){
  int x=5;
  int *a = &x;
  int *a1 = a+1;
  int *a2 = a+3;
  int *a3 = a1+2;
  int **p = &a3;

  /*
  a -> {}
  a1 -> {}
  a2 -> {a3, p}
  a3 -> {a2, p}
  p -> {a2, a3}
  */

}

int main(){
    
    return 0;
}