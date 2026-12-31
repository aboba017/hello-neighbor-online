package lan.installer;

import android.app.Activity;
import android.content.Intent;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.net.Uri;
import android.os.Bundle;
import android.provider.DocumentsContract;
import android.view.*;
import android.widget.*;
import java.io.*;
import java.util.Locale;

public final class Main extends Activity {
    private static final int PICK=20,SAVE=21;
    private static final int INK=0xff132737,CLOUD=0xffffedc8,GOLD=0xffffba52,MINT=0xff82dfc4;
    private boolean ru,busy;
    private int percent=-1;
    private String version;
    private Uri source;
    private Button select;
    private TextView status;
    private ProgressBar bar;
    private LinearLayout group;
    private String tr(String en,String russian){return ru?russian:en;}
    private int dp(int px){return Math.round(px*getResources().getDisplayMetrics().density);}
    private void add(View v,int w,int h,int top){
        LinearLayout.LayoutParams lp=new LinearLayout.LayoutParams(w,h);
        lp.topMargin=dp(top);group.addView(v,lp);
    }
    private TextView text(String s,int size,int color,int margin){
        TextView t=new TextView(this);
        t.setText(s);t.setTextColor(color);t.setTextSize(size);t.setGravity(Gravity.CENTER);
        t.setLineSpacing(dp(2),1);add(t,-1,-2,margin);return t;
    }
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        ru="ru".equals(Locale.getDefault().getLanguage());
        try{version=getPackageManager().getPackageInfo(getPackageName(),0).versionName;}
        catch(Exception e){finish();return;}
        if(state!=null)source=state.getParcelable("base");
        getWindow().setStatusBarColor(INK);getWindow().setNavigationBarColor(INK);
        ScrollView scroll=new ScrollView(this);scroll.setFillViewport(true);scroll.setBackgroundColor(INK);
        group=new LinearLayout(this);group.setOrientation(LinearLayout.VERTICAL);
        group.setGravity(Gravity.CENTER);group.setPadding(dp(24),dp(26),dp(24),dp(28));
        scroll.addView(group,new ScrollView.LayoutParams(-1,-2));
        ImageView icon=new ImageView(this);icon.setImageResource(getApplicationInfo().icon);add(icon,dp(88),dp(88),0);
        text("HELLO NEIGHBOR",26,CLOUD,10).setTypeface(Typeface.DEFAULT_BOLD);
        text("LAN CO-OP   /   "+version,16,MINT,3).setLetterSpacing(.12f);
        text(tr("Select your own APK for build 648. Then choose where to save the LAN edition.",
            "Выбери свой APK игры сборки 648. Затем укажи, куда сохранить версию с кооперативом."),16,CLOUD,26);
        text("2.3.55   •   ARM64   •   SHA-256   75d3960f…44e8c",12,MINT,12);
        select=new Button(this);
        select.setText(tr("Choose game APK","Выбрать APK игры"));select.setTextColor(INK);
        select.setTypeface(Typeface.DEFAULT_BOLD);
        GradientDrawable bg=new GradientDrawable();bg.setColor(GOLD);bg.setCornerRadius(dp(14));select.setBackground(bg);
        add(select,dp(272),dp(56),24);
        bar=new ProgressBar(this,null,android.R.attr.progressBarStyleHorizontal);
        bar.setMax(100);add(bar,-1,dp(9),22);
        status=text(tr("Works offline. The original file stays intact.","Работает без сети. Исходный файл останется на месте."),15,CLOUD,12);
        select.setOnClickListener(v->{
            Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT).setType("*/*").addCategory(Intent.CATEGORY_OPENABLE);
            startActivityForResult(i,PICK);
        });
        setContentView(scroll);
    }
    @Override protected void onSaveInstanceState(Bundle b){
        super.onSaveInstanceState(b);b.putParcelable("base",source);
    }
    private void progress(int value){
        if(value!=percent){percent=value;runOnUiThread(()->bar.setProgress(value));}
    }
    private void work(boolean running,String message){
        busy=running;select.setEnabled(!running);select.setAlpha(running?.55f:1f);
        if(running)getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        else getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        status.setText(message);
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(busy)return;
        if(result!=RESULT_OK || data==null || data.getData()==null){
            work(false,tr("Cancelled.","Отменено."));return;
        }
        Uri uri=data.getData();
        if(!"content".equals(uri.getScheme()))return;
        if(request==PICK){
            source=uri;progress(0);
            work(true,tr("Checking your game…","Проверяю исходную игру…"));
            new Thread(()->build(null)).start();
        }else if(request==SAVE && source!=null && !source.equals(uri)){
            progress(0);work(true,tr("Building the LAN APK…","Собираю APK с кооперативом…"));
            new Thread(()->build(uri)).start();
        }
    }
    private void build(Uri destination){
        String name="HelloNeighbor-LAN-"+version+"-arm64.apk";
        try(InputStream plan=getAssets().open("recipe.hnp");
            InputStream src=getContentResolver().openInputStream(source)){
            Recipe patch=new Recipe(plan);
            if(destination==null){
                patch.verify(src,this::progress);
                runOnUiThread(()->{
                    if(isFinishing() || isDestroyed())return;
                    work(false,tr("Game verified. Choose a destination.","Игра проверена. Выбери папку для сохранения."));
                    Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("application/vnd.android.package-archive")
                        .addCategory(Intent.CATEGORY_OPENABLE).putExtra(Intent.EXTRA_TITLE,name);
                    startActivityForResult(i,SAVE);
                });
            }else{
                try(OutputStream dst=getContentResolver().openOutputStream(destination,"w")){
                    patch.apply(src,dst,this::progress);
                }
                progress(100);
                runOnUiThread(()->work(false,tr("Verified. Open the saved file in Files to install it.",
                    "Проверка пройдена. Открой сохранённый APK в файловом менеджере для установки.")+"\n"+name));
            }
        }catch(Exception e){
            if(destination!=null && DocumentsContract.isDocumentUri(this,destination)){
                try{DocumentsContract.deleteDocument(getContentResolver(),destination);}catch(Exception ignored){}
            }
            progress(0);
            runOnUiThread(()->work(false,destination==null?
                tr("Cannot verify this file. Select the matching APK for 2.3.55 build 648.",
                   "Не удалось проверить файл. Нужен совместимый APK версии 2.3.55, сборка 648."):
                tr("Could not save a verified APK. Check free space and try again.",
                   "Не удалось сохранить проверенный APK. Проверь свободное место и повтори попытку.")));
        }
    }
    @Override public void onBackPressed(){if(!busy)super.onBackPressed();}
}
