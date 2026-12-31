package lan;

import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.function.BooleanSupplier;

public class LanTest {
    static void check(boolean ok,String description){
        if(!ok)throw new AssertionError(description);
        System.out.println("PASS  "+description);
    }
    static void waitFor(BooleanSupplier ok,String what)throws Exception{
        long limit=Lan.now()+5200;
        while(!ok.getAsBoolean() && Lan.now()<limit)Thread.sleep(10);
        check(ok.getAsBoolean(),what);
    }
    static Lan join(String name){Lan l=new Lan(name);l.join("127.0.0.1");return l;}
    static boolean equals(byte[] a,byte[] b){return Arrays.equals(a,b);}
    public static void main(String[] args)throws Exception{
        check(Lan.valid("Сосед_01") && !Lan.valid("   ") && !Lan.valid("A|B") && !Lan.valid("12345678901234567"),"names");
        try{Lan.address("1.1.1.1");throw new AssertionError();}catch(java.io.IOException ok){check(true,"LAN addresses only");}
        try(Lan h=new Lan("Хозяин")){
            h.host();waitFor(()->h.mode==Lan.ROOM,"host");Thread.sleep(180);
            try(DatagramSocket s=new DatagramSocket()){
                s.setSoTimeout(2000);
                Lan.wire(s,InetAddress.getByName("127.0.0.1"),Lan.DISC,Lan.ASK);
                DatagramPacket p=new DatagramPacket(new byte[200],200);s.receive(p);
                check(new String(p.getData(),0,p.getLength(),StandardCharsets.UTF_8).equals(Lan.AD+"|Хозяин|1"),"discovery");
            }
            try(Lan a=join("Лев")){
                waitFor(()->a.count()==2,"two members");
                try(Lan dup=join("лев")){waitFor(()->dup.mode==Lan.ENDED && dup.note.contains("занят"),"duplicate nick rejected");}
                try(Lan b=join("Инна");Lan c=join("Петя")){
                    waitFor(()->h.count()==4 && a.count()==4 && b.count()==4 && c.count()==4,"four members, all rosters");
                    check(h.participants()==15 && b.participants()==15,"all four in scene barrier");
                    try(Lan e=join("Лишний")){waitFor(()->e.mode==Lan.ENDED && e.note.contains("заполнено"),"fifth rejected");}
                    check(!a.start(2) && !h.start(1),"start guarded");
                    for(int act=1;act<=4;act++){
                        for(Lan x:new Lan[]{h,a,b,c})x.ready(true);
                        waitFor(()->h.canStart(),"ready");
                        check(h.start(act),"start "+act);
                        final int chapter=act;
                        waitFor(()->a.chapter==chapter && b.chapter==chapter && c.chapter==chapter && c.epoch==chapter,"shared chapter and round");
                        byte[] frame=new byte[13000];new Random(82*act).nextBytes(frame);
                        byte[] pose={1,5,(byte)act};
                        for(int i=0;i<50;i++){if(i%3==1)continue;h.publish(new byte[200]);Thread.sleep(i%5);}
                        h.publish(frame);b.publish(pose);
                        waitFor(()->equals(frame,c.frames()[0]) && equals(frame,a.frames()[0]) && equals(pose,h.frames()[b.me]) && equals(pose,a.frames()[b.me]),"host state + client relay after dropped samples");
                        if(act==1)try(Lan e=join("Новый")){waitFor(()->e.note.contains("началась"),"late join rejected");}
                        h.back();waitFor(()->a.mode==Lan.ROOM && b.mode==Lan.ROOM && c.mode==Lan.ROOM && c.frames()[0]==null,"round cleanup");
                    }
                    b.close();waitFor(()->c.count()==3 && h.count()==3,"disconnect");
                    check((c.participants()&(1<<b.me))==0,"left member no longer blocks scene");
                    try(Lan replacement=join("Борис")){waitFor(()->replacement.count()==4 && c.count()==4,"slot reused");}
                    h.close();waitFor(()->a.mode==Lan.ENDED && c.mode==Lan.ENDED,"host quit");
                }
            }
        }
        System.out.println("RESULT PASS");
    }
}
