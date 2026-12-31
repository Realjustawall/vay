package dev.vay.form;
public class Probe {
 public static void main(String[] args){
  Core a=new Core(),b=new Core();
  if(a.rows!=7||a.kind(0)!=2||!a.label(3).equals("+"))throw new AssertionError();
  a.apply(0,15);a.apply(1,3);
  double[] expected={18,12,45,5};
  for(int i=3;i<7;i++){
   if(a.apply(i,0)!=0||a.values[2]!=expected[i-3])throw new AssertionError();
   if(b.apply(6,0)!=4||b.values[2]!=0)throw new AssertionError();
  }
  if(a.apply(-1,0)!=6||a.apply(7,0)!=6)throw new AssertionError();
  System.out.println("JNI calculator event isolation and error paths passed");
 }
}