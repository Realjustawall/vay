package dev.vay.form;
import java.nio.charset.StandardCharsets;

public final class Core {
 static {System.loadLibrary("vayform");}
 private static native int count(int slots);
 private static native int meta(int row,int field);
 private static native double initial(int slot);
 private static native double read(int slot);
 private static native void restore(int slot,double value);
 private static native int event(int row,double input);
 public final int rows=count(0);
 final double[] values=new double[count(1)];
 public Core(){for(int i=0;i<values.length;i++)values[i]=initial(i);}
 int kind(int i){return meta(i,-2);}
 int slot(int i){return meta(i,-1);}
 String label(int i){
  byte[] bytes=new byte[512];int n=0;
  while(n<bytes.length){int v=meta(i,n);if(v<0)break;bytes[n++]=(byte)v;}
  return new String(bytes,0,n,StandardCharsets.UTF_8);
 }
 int apply(int i,double input){
  synchronized(Core.class){
   for(int j=0;j<values.length;j++)restore(j,values[j]);
   int result=event(i,input);
   if(result==0)values[slot(i)]=read(slot(i));
   return result;
  }
 }
}
