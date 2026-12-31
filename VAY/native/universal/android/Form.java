package dev.vay.form;

import android.app.Activity;
import android.os.Bundle;
import android.text.*;
import android.widget.*;
import android.view.*;
import java.math.BigDecimal;

public final class Form extends Activity {
 final Core core=new Core();
 final TextView[] controls=new TextView[core.rows];
 TextView status;
 boolean updating;
 static final String[] errors={"","Invalid storage.","Enter a valid number.","Enter two valid numbers.",
  "Cannot divide by zero.","Number exceeds the supported range.","Invalid event."};
 String formatted(int i){
  double x=core.values[core.slot(i)];
  return Double.isFinite(x)?BigDecimal.valueOf(x).stripTrailingZeros().toPlainString():"—";
 }
 void change(int row,double value){
  if(updating)return;
  int result=core.apply(row,value);
  status.setText(errors[result]);
  if(result!=0)return;
  updating=true;
  for(int i=0;i<core.rows;i++){
   int kind=core.kind(i);
   if((kind==3||kind==2&&i!=row)&&core.slot(i)==core.slot(row))controls[i].setText(formatted(i));
  }
  updating=false;
 }
 protected void onSaveInstanceState(Bundle bundle){
  super.onSaveInstanceState(bundle);
  bundle.putDoubleArray("values",core.values.clone());
 }
 protected void onCreate(Bundle saved){
  super.onCreate(saved);
  double[] values=saved==null?null:saved.getDoubleArray("values");
  if(values!=null&&values.length==core.values.length)System.arraycopy(values,0,core.values,0,values.length);
  ScrollView scroll=new ScrollView(this);
  LinearLayout col=new LinearLayout(this);
  col.setOrientation(LinearLayout.VERTICAL);
  int padding=Math.round(20*getResources().getDisplayMetrics().density);
  scroll.setOnApplyWindowInsetsListener((v,in)->{
   v.setPadding(in.getSystemWindowInsetLeft(),in.getSystemWindowInsetTop(),in.getSystemWindowInsetRight(),in.getSystemWindowInsetBottom());
   return in;
  });
  col.setPadding(padding,padding,padding,padding);
  scroll.addView(col);
  status=new TextView(this);
  status.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
  for(int i=0;i<core.rows;i++){
   int kind=core.kind(i);final int row=i;
   String label=core.label(i);
   if(kind<=3){
    TextView heading=new TextView(this);heading.setText(label);heading.setTextSize(kind==1?26:16);
    if(kind==1)setTitle(label);
    col.addView(heading);
    if(kind<2)continue;
    TextView field=controls[i]=kind==2?new EditText(this):new TextView(this);
    field.setId(View.generateViewId());heading.setLabelFor(field.getId());
    field.setTextSize(21);field.setText(formatted(i));col.addView(field);
    if(kind==2){
     field.setInputType(InputType.TYPE_CLASS_NUMBER|InputType.TYPE_NUMBER_FLAG_SIGNED|InputType.TYPE_NUMBER_FLAG_DECIMAL);
     field.addTextChangedListener(new TextWatcher(){
      public void beforeTextChanged(CharSequence s,int a,int b,int c){}
      public void onTextChanged(CharSequence s,int a,int b,int c){}
      public void afterTextChanged(Editable s){
       double x;
       try{x=Double.parseDouble(s.toString());}catch(NumberFormatException e){x=Double.NaN;}
       change(row,Double.isFinite(x)?x:Double.NaN);
      }
     });
    }else field.setAccessibilityLiveRegion(View.ACCESSIBILITY_LIVE_REGION_POLITE);
   }else{
    Button button=new Button(this);button.setText(label);button.setAllCaps(false);
    button.setOnClickListener(v->change(row,0));col.addView(button);
   }
  }
  col.addView(status);setContentView(scroll);
 }
}
