package lan;

import android.app.*;
import android.os.Bundle;
import android.util.Log;
import com.epicgames.ue4.GameApplication;

public final class App extends GameApplication implements Application.ActivityLifecycleCallbacks {
    Panel panel;
    @Override public void onCreate(){
        super.onCreate();
        registerActivityLifecycleCallbacks(this);
        Log.i("HNCoop","LAN mod 0.1 / 648");
    }
    @Override public void onActivityResumed(Activity a){
        if(!a.getClass().getName().equals("com.epicgames.ue4.GameActivity"))return;
        if(panel!=null && panel.a!=a){panel.dispose();panel=null;}
        if(panel==null)panel=new Panel(a);
        panel.resume();
    }
    @Override public void onActivityPaused(Activity a){if(panel!=null && panel.a==a)panel.pause();}
    @Override public void onActivityDestroyed(Activity a){if(panel!=null && panel.a==a){panel.dispose();panel=null;}}
    @Override public void onActivityCreated(Activity a,Bundle b){}
    @Override public void onActivityStarted(Activity a){}
    @Override public void onActivityStopped(Activity a){}
    @Override public void onActivitySaveInstanceState(Activity a,Bundle b){}
}
