package lan;

import android.app.*;
import android.content.*;
import android.graphics.*;
import android.graphics.drawable.*;
import android.net.wifi.WifiManager;
import android.os.*;
import android.text.*;
import android.util.TypedValue;
import android.view.*;
import android.view.inputmethod.InputMethodManager;
import android.widget.*;
import java.util.*;

final class Panel {
    static final int INK=0xff132737, BLUE=0xff1e3949, CLOUD=0xffffedc8,
        MINT=0xff82dfc4, RED=0xffca4931, GOLD=0xffffba52, SOFT=0xffbbd2cb, FAINT=0xff355364;
    static final int HOME=0, FIND=1, ROOM=2, ABOUT=3, WAIT=4, GAME=5, ASK=6;
    static final String[] ACT={"Акт I","Акт II","Акт III","Финал"};
    final Activity a;
    final Handler handler=new Handler(Looper.getMainLooper());
    final Bridge bridge=new Bridge();
    final SharedPreferences prefs;
    final FrameLayout root;
    final TextView toggle;
    final TextView waiting,invitation,teleport;
    final WindowManager windows;
    final View shield;
    boolean blocking=false;
    int invitationId;
    long invitationUntil;
    final Labels labels;
    final float density;
    Lan net;
    WifiManager.MulticastLock lock;
    FrameLayout shade;
    LinearLayout sheet;
    boolean open,active,disposed;
    int page,selected=1,lastMode=Lan.IDLE;
    String nick,notice="",signature="";
    long refresh,started;
    AlertDialog dialog;
    Panel(Activity activity){
        a=activity;
        windows=a.getWindowManager();
        shield=new View(a){
            @Override public boolean dispatchTouchEvent(MotionEvent event){return true;}
            @Override public boolean dispatchGenericMotionEvent(MotionEvent event){return true;}
        };
        shield.setClickable(true);
        density=a.getResources().getDisplayMetrics().density;
        prefs=a.getSharedPreferences("house.lan.prefs",Context.MODE_PRIVATE);
        nick=prefs.getString("nick","");
        if(!Lan.valid(nick)){
            nick="Игрок"+(1000+new Random().nextInt(9000));
            prefs.edit().putString("nick",nick).apply();
        }
        root=new FrameLayout(a);
        root.setClipChildren(false);
        labels=new Labels();
        root.addView(labels,new FrameLayout.LayoutParams(-1,-1));
        waiting=label("",22,CLOUD,true);
        waiting.setGravity(Gravity.CENTER);waiting.setBackgroundColor(0xe4102230);
        waiting.setClickable(true);waiting.setVisibility(View.GONE);
        root.addView(waiting,new FrameLayout.LayoutParams(-1,-1));
        invitation=label("",16,CLOUD,true);
        invitation.setGravity(Gravity.CENTER);invitation.setBackground(bg(INK,MINT,1,7));
        invitation.setPadding(dp(18),dp(10),dp(18),dp(10));invitation.setVisibility(View.GONE);
        FrameLayout.LayoutParams banner=new FrameLayout.LayoutParams(-2,-2,Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        banner.topMargin=dp(55);root.addView(invitation,banner);
        teleport=button("Телепортироваться к игрокам",GOLD,()->{
            if(net!=null && net.mode==Lan.PLAY && bridge.hud[18]==2)bridge.warp=(int)bridge.hud[21];
        });
        teleport.setVisibility(View.GONE);
        FrameLayout.LayoutParams jump=new FrameLayout.LayoutParams(-2,dp(46),Gravity.BOTTOM|Gravity.CENTER_HORIZONTAL);
        jump.bottomMargin=dp(24);root.addView(teleport,jump);
        toggle=button("КООП  •  LAN",GOLD,()->{
            if(open){hide();return;}
            show(net==null?(prefs.getBoolean("asked",false)?HOME:ASK):forMode(net.mode));
        });
        toggle.setRotation(-2);
        FrameLayout.LayoutParams place=new FrameLayout.LayoutParams(-2,dp(38),Gravity.TOP|Gravity.CENTER_HORIZONTAL);
        place.topMargin=dp(10);
        root.addView(toggle,place);
    }
    void shieldInput(boolean enable){
        if(enable==blocking && (!enable || shield.getParent()!=null))return;
        blocking=enable;
        if(!enable){
            if(shield.getParent()!=null)try{windows.removeViewImmediate(shield);}catch(IllegalArgumentException ignored){}
            return;
        }
        if(open)hide();
        // A NativeActivity can consume touches before the Java view hierarchy.
        // A separate touchable panel keeps those events out of UE's input queue.
        waiting.bringToFront();toggle.setVisibility(View.GONE);
        WindowManager.LayoutParams p=new WindowManager.LayoutParams(-1,-1,
            WindowManager.LayoutParams.TYPE_APPLICATION_PANEL,
            WindowManager.LayoutParams.FLAG_NOT_FOCUSABLE | WindowManager.LayoutParams.FLAG_LAYOUT_IN_SCREEN |
            WindowManager.LayoutParams.FLAG_FULLSCREEN | WindowManager.LayoutParams.FLAG_LAYOUT_NO_LIMITS,
            PixelFormat.TRANSLUCENT);
        p.token=a.getWindow().getDecorView().getWindowToken();
        if(Build.VERSION.SDK_INT>=28)p.layoutInDisplayCutoutMode=WindowManager.LayoutParams.LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES;
        if(p.token!=null && shield.getParent()==null)try{windows.addView(shield,p);}
        catch(WindowManager.BadTokenException ignored){} // The in-window overlay stays active until reattach.
    }
    void rendezvous(boolean playing,long now){
        float[] h=bridge.hud;
        int state=playing?(int)h[18]:0, token=(int)h[21];
        boolean chapter=h[22]==3;
        if(state==2 && invitationId!=token){
            invitationId=token;invitationUntil=now+2800;
            invitation.setText(chapter?"Вас ждут у перехода в следующую главу":"Вас ждут возле катсцены");
        }
        if(state==0)invitationId=0;
        if(state==1 || (playing && h[23]!=0)){
            if(open)hide();
            toggle.setVisibility(View.GONE);
        }
        if(state==1){
            String s="Подождите…\n"+(h[22]==6?"Загрузка вступления":h[22]==5?"Игроки проходят обучение":
                h[22]==4?"Другие игроки ещё смотрят катсцену":h[22]==2?"Запускаем катсцену":
                chapter?"Переход в следующую главу":"Ждём остальных игроков")
                +"    "+(int)h[19]+" / "+(int)h[20];
            if(!s.contentEquals(waiting.getText()))waiting.setText(s);
        }
        waiting.setVisibility(state==1?View.VISIBLE:View.GONE);
        shieldInput(state==1);
        invitation.setVisibility(state==2 && now<invitationUntil && !open?View.VISIBLE:View.GONE);
        teleport.setVisibility(state==2 && !open?View.VISIBLE:View.GONE);
    }
    int dp(float x){return Math.round(x*density);}
    int w(){return (int)(root.getWidth()/density);}
    int h(){return (int)(root.getHeight()/density);}
    void resume(){
        if(disposed)return;
        active=true;handler.removeCallbacks(pump);
        handler.postDelayed(pump,root.getParent()==null?1400:100);
    }
    void pause(){active=false;handler.removeCallbacks(pump);shieldInput(false);}
    void dispose(){
        disposed=true;pause();leave();
        if(dialog!=null)dialog.dismiss();
        if(root.getParent() instanceof ViewGroup)((ViewGroup)root.getParent()).removeView(root);
    }
    void multicast(boolean yes){
        if(yes && lock==null){
            try{
                WifiManager wm=(WifiManager)a.getApplicationContext().getSystemService(Context.WIFI_SERVICE);
                lock=wm.createMulticastLock("HN-LAN");lock.setReferenceCounted(false);lock.acquire();
            }catch(Exception ignored){lock=null;}
        }else if(!yes && lock!=null){
            try{if(lock.isHeld())lock.release();}catch(Exception ignored){}lock=null;
        }
    }
    void leave(){
        if(net!=null)net.close();net=null;multicast(false);lastMode=Lan.IDLE;labels.invalidate();
    }
    int forMode(int mode){
        return mode==Lan.PLAY?GAME:mode==Lan.SEARCH?FIND:mode==Lan.ROOM?ROOM:mode==Lan.CONNECTING?WAIT:HOME;
    }
    final Runnable pump=new Runnable(){
        public void run(){
            if(!active || disposed || a.isFinishing() || a.isDestroyed())return;
            if(root.getParent()==null){
                a.addContentView(root,new ViewGroup.LayoutParams(-1,-1));
                started=Lan.now();
            }
            int mode=net==null?Lan.IDLE:net.mode;
            bridge.pump(net);
            if(mode==Lan.PLAY && bridge.hud[0]==-4){
                notice="Не удалось открыть отдельное сохранение для кооператива";
                leave();mode=Lan.IDLE;show(HOME);
            }
            if(mode==Lan.ROOM)net.ready(bridge.menu());
            if(mode==Lan.PLAY && bridge.hud[0]==4 && net.me==0){net.back();mode=net.mode;}
            if(mode!=lastMode){
                lastMode=mode;
                if(mode==Lan.PLAY){hide();multicast(false);}
                else if(mode==Lan.ENDED){
                    notice=net.note;leave();show(HOME);
                }else if(mode==Lan.ROOM){multicast(net.me==0);show(ROOM);}
                else if(mode==Lan.CONNECTING)show(WAIT);
            }
            long now=Lan.now();
            rendezvous(net!=null && net.mode==Lan.PLAY,now);
            if(now>=refresh){
                refresh=now+340;
                boolean play=net!=null && net.mode==Lan.PLAY;
                boolean showToggle=net!=null || bridge.menu() || bridge.hud[0]<0 || (bridge.hud[0]==0 && now-started>11000);
                boolean cinematic=play && bridge.hud[23]!=0;
                toggle.setVisibility(!blocking && !open && !cinematic && showToggle?View.VISIBLE:View.GONE);
                String caption=play?(bridge.hud[0]==3?"ЗАГРУЗКА…":"LAN   "+net.count()+"/4"):
                    net!=null && net.mode==Lan.ROOM?"ЛОББИ   "+net.count()+"/4":"КООП   •   LAN";
                toggle.setText(caption);
                if(open){
                    String value=stamp();
                    if(!value.equals(signature))render();
                }
            }
            if(mode==Lan.PLAY || labels.visible)labels.invalidate();
            handler.postDelayed(this,mode==Lan.PLAY?45:net!=null?180:420);
        }
    };
    String stamp(){
        StringBuilder b=new StringBuilder().append(w()).append('/').append(h()).append('/').append(page)
            .append(':').append(bridge.state()).append(':').append(nick).append(selected).append(notice);
        if(net!=null){
            b.append(net.mode).append(net.note).append(net.ip).append(Arrays.toString(net.roster())).append(Arrays.toString(net.readiness()));
            if(page==FIND)for(Lan.Room r:sortedRooms())b.append(r.ip).append(r.name).append(r.count);
            if(page==GAME)b.append(bridge.hud[1]).append(bridge.hud[4]).append(bridge.hud[5]).append(bridge.hud[6]);
        }
        return b.toString();
    }
    ArrayList<Lan.Room> sortedRooms(){
        ArrayList<Lan.Room> rooms=new ArrayList<>(net.rooms.values());Collections.sort(rooms,(l,r)->l.ip.compareTo(r.ip));return rooms;
    }
    void show(int where){
        if(disposed)return;
        open=true;page=where;toggle.setVisibility(View.GONE);
        if(shade==null){
            shade=new FrameLayout(a);shade.setBackgroundColor(0xc40b1b27);shade.setClickable(true);
            root.addView(shade,new FrameLayout.LayoutParams(-1,-1));
        }
        render();
    }
    void hide(){
        if(shade!=null){root.removeView(shade);shade=null;}
        open=false;refresh=0;
    }
    void back(){
        if(page==FIND || page==WAIT){leave();show(HOME);}
        else if(page==ABOUT)show(HOME);
        else hide();
    }
    GradientDrawable bg(int fill,int stroke,int width,float radius){
        GradientDrawable d=new GradientDrawable();d.setColor(fill);d.setCornerRadius(dp(radius));
        if(width>0)d.setStroke(dp(width),stroke);return d;
    }
    TextView label(String s,int size,int color,boolean strong){
        TextView t=new TextView(a);
        t.setText(s);t.setTextColor(color);t.setTextSize(TypedValue.COMPLEX_UNIT_DIP,size);
        t.setTypeface(Typeface.create("sans-serif-condensed",strong?Typeface.BOLD:Typeface.NORMAL));
        t.setGravity(Gravity.CENTER_VERTICAL);t.setIncludeFontPadding(false);
        t.setLineSpacing(dp(2),1);
        return t;
    }
    TextView button(String s,int color,Runnable run){
        TextView b=label(s,16,color==GOLD || color==MINT || color==CLOUD?INK:CLOUD,true);
        b.setGravity(Gravity.CENTER);b.setMinimumHeight(dp(40));b.setMinimumWidth(dp(45));
        b.setPadding(dp(13),dp(7),dp(13),dp(7));
        b.setSingleLine();b.setAutoSizeTextTypeUniformWithConfiguration(10,16,1,TypedValue.COMPLEX_UNIT_DIP);
        StateListDrawable d=new StateListDrawable();
        d.addState(new int[]{android.R.attr.state_pressed},bg(RED,CLOUD,1,6));
        d.addState(new int[0],bg(color,color==BLUE?FAINT:INK,1,6));
        b.setBackground(d);b.setFocusable(true);b.setOnClickListener(v->run.run());
        b.setContentDescription(s);return b;
    }
    void enabled(TextView b,boolean enabled){
        b.setEnabled(enabled);b.setAlpha(enabled?1:.48f);
    }
    LinearLayout line(){LinearLayout l=new LinearLayout(a);l.setGravity(Gravity.CENTER_VERTICAL);return l;}
    LinearLayout column(){LinearLayout l=line();l.setOrientation(LinearLayout.VERTICAL);l.setGravity(Gravity.TOP);return l;}
    void add(LinearLayout l,View v,int gap){
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,-2);p.topMargin=dp(gap);l.addView(v,p);
    }
    void grow(LinearLayout l,View v,int gap,float weight){
        LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(0,-2,weight);p.leftMargin=dp(gap);l.addView(v,p);
    }
    void render(){
        if(shade==null)return;
        signature=stamp();shade.removeAllViews();
        boolean small=h()<370;
        int width=Math.min(Math.max(300,w()-38),660);
        ScrollView scroll=new ScrollView(a);scroll.setFillViewport(false);
        scroll.setBackground(bg(INK,FAINT,2,14));scroll.setClipToPadding(false);
        scroll.setOverScrollMode(View.OVER_SCROLL_IF_CONTENT_SCROLLS);
        FrameLayout.LayoutParams p=new FrameLayout.LayoutParams(dp(width),-2,Gravity.CENTER);
        p.setMargins(0,dp(8),0,dp(8));shade.addView(scroll,p);
        sheet=column();int pad=dp(small?13:20);
        sheet.setPadding(pad,pad,pad,pad);scroll.addView(sheet,new ScrollView.LayoutParams(-1,-2));
        LinearLayout title=line();
        title.addView(new House(),new LinearLayout.LayoutParams(dp(48),dp(46)));
        LinearLayout t=column();
        add(t,label("ПРИВЕТ, СОСЕД!    /    КООПЕРАТИВ   •   LAN",11,MINT,true),0);
        String[] names={"Игра по сети","Найти лобби","Лобби","Настройки","Подключение","Совместная игра","Как тебя зовут?"};
        TextView heading=label(names[page],small?23:27,CLOUD,true);heading.setRotation(-1);add(t,heading,3);
        grow(title,t,9,1);title.addView(button(page==ABOUT || page==FIND?"‹  Назад":"×",BLUE,this::back));
        add(sheet,title,0);
        if(!notice.isEmpty())add(sheet,label(notice,14,GOLD,true),7);
        if(page==ASK){
            add(sheet,label("Твой ник будет виден над персонажем. Изменить его сейчас?",16,SOFT,false),13);
            add(sheet,label(nick,25,GOLD,true),10);
            LinearLayout row=line();
            TextView yes=button("Да, изменить",GOLD,this::editNick);
            enabled(yes,bridge.menu());
            grow(row,yes,0,1);grow(row,button("Оставить",BLUE,()->{asked();show(HOME);}),8,1);
            add(sheet,row,16);return;
        }
        if(page==HOME){
            add(sheet,label("Твой ник    "+nick,18,CLOUD,true),12);
            add(sheet,label(bridge.menu()?"Подключитесь к одной сети Wi-Fi или точке доступа.":bridge.state()+"  ·  Для старта откройте главное меню игры.",14,SOFT,false),5);
            LinearLayout row=line();
            TextView host=button("Создать лобби",GOLD,()->{
                leave();notice="";net=new Lan(nick);net.host();show(WAIT);
            });
            TextView find=button("Найти лобби",MINT,()->{
                leave();notice="";multicast(true);net=new Lan(nick);net.search();show(FIND);
            });
            grow(row,host,0,1);grow(row,find,8,1);add(sheet,row,16);
            add(sheet,button("Настройки мультиплеера",BLUE,()->{notice="";show(ABOUT);}),8);
            add(sheet,label("До 4 игроков    /    Фанатская сборка 0.4    /    2.3.55",12,SOFT,false),11);
            return;
        }
        if(page==ABOUT){
            add(sheet,label(nick,23,GOLD,true),13);
            TextView rename=button("Изменить ник",MINT,this::editNick);enabled(rename,bridge.menu());
            add(sheet,rename,12);
            add(sheet,label("Ник меняется в главном меню вне лобби. Для поиска лобби устройствам нужна общая локальная сеть.",15,SOFT,false),10);
            add(sheet,label(bridge.state()+"    •    Сборка 648    •    ARM64",13,MINT,true),10);return;
        }
        if(net==null)return;
        if(page==WAIT){
            add(sheet,label(net.ip.isEmpty()?"Создаём лобби…":"Подключаемся к "+net.ip+"…",17,CLOUD,true),12);
            add(sheet,button("Отмена",BLUE,this::back),15);return;
        }
        if(page==FIND){
            add(sheet,button("Ввести IP хоста",GOLD,this::manual),12);
            List<Lan.Room> found=sortedRooms();
            if(found.isEmpty())add(sheet,label("Ищем лобби в этой сети…",18,CLOUD,true),13);
            for(Lan.Room r:found){
                TextView item=button(r.name+"      "+r.ip+"     "+r.count+"/4     ›",BLUE,()->connect(r.ip));enabled(item,r.count<4);add(sheet,item,7);
            }
            add(sheet,label(net.note.isEmpty()?"Если точка доступа блокирует поиск, введите IP с экрана хоста.":net.note,14,SOFT,false),11);
            return;
        }
        boolean host=net.me==0;
        if(page==GAME){
            float[] s=bridge.hud;
            add(sheet,label(ACT[Math.max(0,Math.min(3,net.chapter-1))]+"     /     "+net.count()+" из 4     /     "+bridge.state(),18,CLOUD,true),12);
            StringBuilder b=new StringBuilder();for(String n:net.roster())if(n!=null)b.append(b.length()==0?"":"    ·    ").append(n);
            add(sheet,label(b.toString(),16,MINT,true),8);
            add(sheet,label("Карта "+(int)s[1]+"     Игроки рядом "+(int)s[4]+"     Сосед "+(s[3]>0?"есть":"—")+"\nОбъекты "+(int)s[5]+"     Физика "+(int)s[6],14,SOFT,false),10);
            add(sheet,button("Продолжить",MINT,this::hide),12);
            if(host)add(sheet,button("Вернуть всех в лобби",BLUE,()->{if(net!=null)net.back();}),7);
            else add(sheet,button("Выйти из игры по сети",RED,()->{leave();hide();}),7);
            return;
        }
        String[] people=net.roster();boolean[] ready=net.readiness();
        LinearLayout top=line();
        grow(top,label((host?"Мой IP   ":"Хост   ")+(net.ip.isEmpty()?"поиск по LAN":net.ip),14,SOFT,true),0,1);
        top.addView(label(net.count()+" / 4",17,GOLD,true));add(sheet,top,8);
        for(int row=0;row<2;row++){
            LinearLayout pair=line();
            for(int col=0;col<2;col++){
                int i=row*2+col;
                String s=people[i]==null?"Свободно":people[i]+(i==0?"   ★":"")+(i==net.me?"  (ты)":"");
                TextView member=label((i+1)+"    "+s,15,people[i]==null?SOFT:ready[i]?MINT:GOLD,true);
                member.setPadding(dp(10),dp(8),dp(4),dp(8));member.setBackground(bg(BLUE,FAINT,0,5));
                member.setSingleLine();member.setEllipsize(TextUtils.TruncateAt.END);
                grow(pair,member,col*7,1);
            }
            add(sheet,pair,5);
        }
        if(host){
            LinearLayout chapters=line();
            for(int j=1;j<=4;j++){
                final int act=j;
                grow(chapters,button(ACT[j-1],selected==j?GOLD:BLUE,()->{selected=act;render();}),j==1?0:5,1);
            }
            add(sheet,chapters,10);
        }
        String status=!bridge.menu()?bridge.state():net.count()<2?"Ожидаем ещё одного игрока…":
            host?(net.canStart()?"Все готовы":"Ждём, пока все откроют главное меню…"):"Главу выбирает хост. Игра запустится автоматически.";
        add(sheet,label(status,14,SOFT,false),7);
        LinearLayout actions=line();
        grow(actions,button(host?"Закрыть лобби":"Выйти",BLUE,()->{leave();show(HOME);}),0,1);
        if(host){
            TextView launch=button("Начать  ›",MINT,()->{if(net!=null && net.start(selected))hide();});
            enabled(launch,net.canStart());grow(actions,launch,8,1.1f);
        }
        add(sheet,actions,9);
        if(!net.note.isEmpty())add(sheet,label(net.note,12,GOLD,false),5);
    }
    void asked(){prefs.edit().putBoolean("asked",true).putString("nick",nick).apply();}
    void editNick(){if(net==null && bridge.menu())edit(true);}
    void manual(){edit(false);}
    void edit(boolean name){
        if(dialog!=null && dialog.isShowing())return;
        EditText field=new EditText(a);
        field.setSingleLine();field.setInputType(name?InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS:InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_URI);
        field.setFilters(new InputFilter[]{new InputFilter.LengthFilter(name?16:15)});
        if(name){field.setText(nick);field.selectAll();}else field.setHint("192.168.43.1");
        dialog=new AlertDialog.Builder(a).setTitle(name?"Ник игрока":"IP хоста").setView(field)
            .setPositiveButton(name?"Сохранить":"Войти",null).setNegativeButton("Отмена",null).create();
        dialog.setOnShowListener(d->{
            dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
                String value=field.getText().toString().trim();
                if(name){
                    if(!bridge.menu() || net!=null){dialog.dismiss();return;}
                    if(!Lan.valid(value)){field.setError("От 1 до 16 букв, цифр, пробелов или знаков . _ -");return;}
                    nick=value;asked();dialog.dismiss();show(HOME);
                }else{
                    try{Lan.address(value);}catch(Exception err){field.setError("Нужен локальный IPv4-адрес");return;}
                    dialog.dismiss();connect(value);
                }
            });
            field.requestFocus();
            field.postDelayed(()->((InputMethodManager)a.getSystemService(Context.INPUT_METHOD_SERVICE)).showSoftInput(field,InputMethodManager.SHOW_IMPLICIT),160);
        });
        dialog.show();
    }
    void connect(String ip){
        leave();notice="";net=new Lan(nick);net.join(ip);show(WAIT);
    }
    final class House extends View {
        final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        House(){super(a);}
        @Override protected void onDraw(Canvas c){
            c.save();c.scale(getWidth()/52f,getHeight()/50f);c.rotate(-6,26,25);
            p.setColor(GOLD);Path roof=new Path();roof.moveTo(1,22);roof.lineTo(30,1);roof.lineTo(51,20);roof.lineTo(47,21);roof.lineTo(43,45);roof.lineTo(9,47);roof.lineTo(7,22);roof.close();
            c.drawPath(roof,p);p.setColor(RED);c.drawRect(10,5,16,14,p);
            p.setColor(INK);c.drawCircle(26,24,6,p);Path key=new Path();key.moveTo(26,22);key.lineTo(32,39);key.lineTo(21,39);key.close();c.drawPath(key,p);c.restore();
        }
    }
    final class Labels extends View {
        final Paint p=new Paint(Paint.ANTI_ALIAS_FLAG);
        boolean visible;
        Labels(){super(a);p.setTypeface(Typeface.DEFAULT_BOLD);p.setTextAlign(Paint.Align.CENTER);p.setTextSize(dp(14));}
        @Override protected void onDraw(Canvas c){
            visible=false;
            if(net==null || net.mode!=Lan.PLAY || open)return;
            String[] roster=net.roster();float[] s=bridge.hud;
            for(int i=0;i<4;i++){
                if(i==net.me || roster[i]==null)continue;
                float x=s[8+2*i]*getWidth(),y=s[9+2*i]*getHeight();
                if(x<=0 || y<=0 || x>=getWidth() || y>=getHeight())continue;
                visible=true;float b=p.measureText(roster[i])/2+dp(9);
                x=Math.max(b,Math.min(getWidth()-b,x));y=Math.max(dp(30),y);
                p.setColor(0xdf122737);c.drawRoundRect(x-b,y-dp(28),x+b,y-dp(3),dp(6),dp(6),p);
                p.setColor(i==0?GOLD:MINT);c.drawText(roster[i],x,y-dp(10),p);
                c.drawCircle(x,y+dp(1),dp(2.3f),p);
            }
        }
    }
}
