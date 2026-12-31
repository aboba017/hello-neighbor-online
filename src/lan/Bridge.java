package lan;

import android.util.Log;

final class Bridge {
    final float[] hud=new float[24];
    private boolean linked=false,failed=false;
    private int round,epoch;
    private Lan owner;
    int warp;
    private static native byte[] exchange(int round,int chapter,int slot,byte[][] peers,float[] hud,int roster,int warp);
    void pump(Lan lobby){
        if(failed)return;
        try{
            if(!linked){System.loadLibrary("hncoop");linked=true;}
            boolean play=lobby!=null && lobby.mode==Lan.PLAY;
            if(play && (owner!=lobby || epoch!=lobby.epoch)){
                owner=lobby;epoch=lobby.epoch;round++;
            }
            byte[] result=exchange(play?round:0,play?lobby.chapter:0,play?lobby.me:-1,play?lobby.frames():null,hud,
                play?lobby.participants():0,play?warp:0);
            warp=0;
            if(play && result!=null)lobby.publish(result);
        }catch(LinkageError e){failed=true;hud[0]=-3;Log.e("HNCoop","Engine bridge unavailable",e);}
    }
    boolean menu(){return hud[0]==1;}
    String state(){
        switch((int)hud[0]){
            case -3:return "Модуль UE4 не загрузился";
            case -2:return "Ошибка потока UE4";
            case -1:return "Не удалось открыть карту";
            case 1:return "Главное меню";
            case 2:return hud[2]==1?"В игре":"Сцена игры";
            case 3:return "Загрузка главы…";
            case 4:return "Возврат в меню";
            case 5:return "Неизвестная карта";
            default:return "Ожидание UE4…";
        }
    }
}
