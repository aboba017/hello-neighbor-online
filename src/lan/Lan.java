package lan;

import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.util.*;
import java.util.concurrent.*;
import java.util.concurrent.atomic.AtomicInteger;

/** One instance per lobby or search. Network I/O never runs on an Android or UE thread. */
public final class Lan implements AutoCloseable {
    static final int PORT=38471, DISC=38472, MAGIC=0x484E3407, MAX=49152;
    static final int HELLO=1, WELCOME=2, REJECT=3, ROSTER=4, START=5,
                     SAMPLE=6, PING=7, READY=8, MENU=9;
    static final String ASK="HN4/648/7/?", AD="HN4/648/7/!";
    public static final int IDLE=0, SEARCH=1, CONNECTING=2, ROOM=3, PLAY=4, ENDED=5;
    public volatile int mode=IDLE, me=-1, chapter=0, epoch=0;
    public volatile String note="", ip="";
    public final String nick;
    private final String[] names=new String[4];
    private final boolean[] ready=new boolean[4];
    private final byte[][] latest=new byte[4][];
    private final long[] arrival=new long[4];
    private final Link[] links=new Link[4];
    private volatile ServerSocket server;
    private volatile DatagramSocket udp;
    private volatile Socket connecting;
    private final AtomicInteger halfOpen=new AtomicInteger();
    public final Map<String,Room> rooms=new ConcurrentHashMap<>();
    public static final class Room {
        public final String ip,name;
        public final int count;
        public final long time=now();
        Room(String ip,String name,int count){this.ip=ip;this.name=name;this.count=count;}
    }
    public static long now(){return System.nanoTime()/1000000L;}
    static Thread run(String tag,Runnable task){
        Thread t=new Thread(task,"HN4-"+tag);t.setDaemon(true);t.start();return t;
    }
    public static String clean(String s){
        if(s==null)return "";
        return s.trim().replaceAll("[^\\p{L}\\p{Nd} _.-]","").replaceAll(" +"," ").trim();
    }
    public static boolean valid(String s){return s!=null && s.length()>=1 && s.length()<=16 && s.equals(clean(s));}
    public Lan(String nick){if(!valid(nick))throw new IllegalArgumentException("Ник");this.nick=nick;}
    public synchronized String[] roster(){return names.clone();}
    public synchronized boolean[] readiness(){return ready.clone();}
    public synchronized int count(){int n=0;for(String s:names)if(s!=null)n++;return n;}
    public synchronized int participants(){
        int mask=0;for(int i=0;i<4;i++)if(names[i]!=null)mask|=1<<i;
        return mask;
    }
    public synchronized boolean canStart(){
        if(mode!=ROOM || me!=0 || count()<2)return false;
        for(int i=0;i<4;i++)if(names[i]!=null && !ready[i])return false;
        return true;
    }
    public synchronized void ready(boolean value){
        if(mode!=ROOM || me<0 || ready[me]==value)return;
        ready[me]=value;
        if(me==0)broadcastRoster();else if(links[0]!=null)links[0].send(packet(READY,d->d.writeBoolean(value)));
    }
    public synchronized boolean start(int act){
        if(!canStart() || act<1 || act>4)return false;
        epoch++;chapter=act;resetFrames();mode=PLAY;
        broadcast(packet(START,d->{d.writeInt(epoch);d.writeByte(act);}));
        return true;
    }
    public synchronized void back(){
        if(mode!=PLAY || me!=0)return;
        mode=ROOM;chapter=0;resetFrames();Arrays.fill(ready,false);
        broadcast(packet(MENU,d->d.writeInt(epoch)));broadcastRoster();
    }
    void resetFrames(){Arrays.fill(latest,null);Arrays.fill(arrival,0);}
    public synchronized byte[][] frames(){
        byte[][] result=latest.clone();long t=now();
        for(int i=0;i<4;i++)if(i==me || names[i]==null || t-arrival[i]>2200)result[i]=null;
        return result;
    }
    public synchronized void publish(byte[] state){
        if(mode!=PLAY || state==null || state.length==0 || state.length>MAX)return;
        relay(me,state);
    }
    void relay(int owner,byte[] state){
        byte[] msg=packet(SAMPLE,d->{d.writeInt(epoch);d.writeByte(owner);d.write(state);});
        for(Link link:links)if(link!=null && link.slot!=owner)link.sample(owner,msg);
    }
    static boolean local(InetAddress a){
        return a instanceof Inet4Address && (a.isSiteLocalAddress() || a.isLoopbackAddress() || a.isLinkLocalAddress());
    }
    static InetAddress address(String s)throws IOException{
        if(!s.matches("[0-9]{1,3}(\\.[0-9]{1,3}){3}"))throw new IOException();
        String[] parts=s.split("\\.");byte[] a=new byte[4];
        for(int i=0;i<4;i++){int n=Integer.parseInt(parts[i]);if(n>255)throw new IOException();a[i]=(byte)n;}
        InetAddress addr=InetAddress.getByAddress(a);if(!local(addr))throw new IOException();return addr;
    }
    static List<InterfaceAddress> interfaces(){
        ArrayList<InterfaceAddress> r=new ArrayList<>();
        try{
            Enumeration<NetworkInterface> it=NetworkInterface.getNetworkInterfaces();
            while(it!=null && it.hasMoreElements()){
                NetworkInterface n=it.nextElement();
                if(!n.isUp() || n.isLoopback())continue;
                for(InterfaceAddress a:n.getInterfaceAddresses())if(local(a.getAddress()))r.add(a);
            }
        }catch(Exception ignored){}
        return r;
    }
    static String ips(){
        StringBuilder b=new StringBuilder();
        for(InterfaceAddress a:interfaces()){if(b.length()>0)b.append("  /  "); b.append(a.getAddress().getHostAddress());}
        return b.toString();
    }
    static void wire(DatagramSocket socket,InetAddress ip,int port,String msg)throws IOException{
        byte[] data=msg.getBytes(StandardCharsets.UTF_8);
        socket.send(new DatagramPacket(data,data.length,ip,port));
    }
    public synchronized void search(){
        if(mode!=IDLE)return;mode=SEARCH;
        run("поиск",()->{
            try(DatagramSocket s=new DatagramSocket()){
                udp=s;s.setBroadcast(true);s.setSoTimeout(240);long next=0;
                while(mode==SEARCH){
                    if(now()>=next){
                        next=now()+1200;
                        Set<InetAddress> group=new LinkedHashSet<>();
                        group.add(InetAddress.getByName("255.255.255.255"));
                        for(InterfaceAddress a:interfaces())if(a.getBroadcast()!=null)group.add(a.getBroadcast());
                        for(InetAddress a:group)try{wire(s,a,DISC,ASK);}catch(IOException ignored){}
                        for(Room r:rooms.values())if(now()-r.time>4200)rooms.remove(r.ip,r);
                    }
                    DatagramPacket p=new DatagramPacket(new byte[256],256);
                    try{s.receive(p);}catch(SocketTimeoutException retry){continue;}
                    if(!local(p.getAddress()) || p.getPort()!=DISC)continue;
                    String[] a=new String(p.getData(),0,p.getLength(),StandardCharsets.UTF_8).split("\\|",-1);
                    if(a.length!=3 || !AD.equals(a[0]) || !valid(a[1]) || !a[2].matches("[1-4]"))continue;
                    String ip=p.getAddress().getHostAddress();
                    rooms.put(ip,new Room(ip,a[1],Integer.parseInt(a[2])));
                }
            }catch(Exception e){if(mode==SEARCH)note="Автопоиск недоступен. Введите IP хоста.";}
        });
    }
    void respond(){
        try(DatagramSocket s=new DatagramSocket(DISC)){
            udp=s;s.setSoTimeout(1200);
            while(mode!=ENDED){
                DatagramPacket p=new DatagramPacket(new byte[96],96);
                try{s.receive(p);}catch(SocketTimeoutException retry){continue;}
                if(mode!=ROOM || !local(p.getAddress()))continue;
                if(ASK.equals(new String(p.getData(),0,p.getLength(),StandardCharsets.UTF_8)))
                    wire(s,p.getAddress(),p.getPort(),AD+"|"+nick+"|"+count());
            }
        }catch(Exception e){if(mode!=ENDED)note="Для подключения используйте IP хоста.";}
    }
    public synchronized void host(){
        if(mode!=IDLE)return;mode=CONNECTING;
        run("хост",()->{
            try(ServerSocket ss=new ServerSocket()){
                ss.setReuseAddress(true);ss.bind(new InetSocketAddress(PORT),8);
                String addr=ips();
                synchronized(this){
                    if(mode!=CONNECTING)return;
                    server=ss;ip=addr;me=0;names[0]=nick;mode=ROOM;
                }
                run("объявление",this::respond);
                while(mode!=ENDED){
                    Socket s=ss.accept();
                    if(!local(s.getInetAddress()) || halfOpen.get()>=6){quiet(s);continue;}
                    halfOpen.incrementAndGet();
                    run("вход",()->{try{accept(s);}finally{halfOpen.decrementAndGet();}});
                }
            }catch(Exception e){end("Не удалось создать лобби. Проверьте Wi-Fi и порт "+PORT+".");}
        });
    }
    void accept(Socket s){
        Link l=null;
        try{
            l=new Link(s);
            DataInputStream d=l.read();
            if(d.readUnsignedByte()!=HELLO || d.readInt()!=MAGIC)throw new IOException();
            String name=d.readUTF();String reason="";
            synchronized(this){
                int slot=1;while(slot<4 && names[slot]!=null)slot++;
                if(mode!=ROOM)reason="Игра уже началась";
                else if(!valid(name))reason="Недопустимый ник";
                else if(slot>=4)reason="Лобби заполнено";
                else for(String n:names)if(name.equalsIgnoreCase(n))reason="Этот ник уже занят";
                if(reason.isEmpty()){
                    final int id=slot;
                    names[id]=name;links[id]=l;l.slot=id;
                    l.send(packet(WELCOME,o->{o.writeInt(MAGIC);o.writeByte(id);}));
                    broadcastRoster();l.launch();return;
                }
            }
            final String why=reason;l.write(packet(REJECT,o->o.writeUTF(why)));
        }catch(Exception ignored){}
        quiet(s);
    }
    public synchronized void join(String host){
        if(mode!=IDLE)return;mode=CONNECTING;ip=host;
        run("подключение",()->{
            Socket s=new Socket();
            try{
                InetAddress a=address(host);connecting=s;
                if(mode!=CONNECTING){quiet(s);return;}
                s.connect(new InetSocketAddress(a,PORT),4000);
                Link l=new Link(s);l.slot=0;
                l.write(packet(HELLO,d->{d.writeInt(MAGIC);d.writeUTF(nick);}));
                DataInputStream d=l.read();int type=d.readUnsignedByte();
                if(type==REJECT){String r=d.readUTF();quiet(s);end(r.length()<96?r:"Отказано во входе");return;}
                if(type!=WELCOME || d.readInt()!=MAGIC)throw new IOException();
                int id=d.readUnsignedByte();if(id<1 || id>3)throw new IOException();
                synchronized(this){
                    if(mode!=CONNECTING){quiet(s);return;}
                    me=id;links[0]=l;connecting=null;mode=ROOM;l.launch();
                }
            }catch(Exception ex){quiet(s);end("Не удалось войти. Проверьте IP и подключение к одной сети.");}
        });
    }
    interface Encoder{void put(DataOutputStream d)throws IOException;}
    static byte[] packet(int type,Encoder f){
        try{
            ByteArrayOutputStream buf=new ByteArrayOutputStream();DataOutputStream d=new DataOutputStream(buf);
            d.writeByte(type);f.put(d);return buf.toByteArray();
        }catch(IOException impossible){throw new AssertionError(impossible);}
    }
    void broadcast(byte[] bytes){for(Link l:links)if(l!=null)l.send(bytes);}
    void broadcastRoster(){
        broadcast(packet(ROSTER,d->{for(int i=0;i<4;i++){d.writeUTF(names[i]==null?"":names[i]);d.writeBoolean(ready[i]);}}));
    }
    synchronized void received(Link l,DataInputStream d)throws IOException{
        if(mode==ENDED || links[l.slot]!=l)return;
        int type=d.readUnsignedByte();
        if(type==PING)return;
        if(type==SAMPLE){
            int seq=d.readInt(),owner=d.readUnsignedByte();
            if(mode!=PLAY || seq!=epoch)return;
            if(owner>=4 || (me==0 && owner!=l.slot) || owner==me || names[owner]==null || d.available()>MAX)throw new IOException();
            byte[] sample=new byte[d.available()];d.readFully(sample);latest[owner]=sample;arrival[owner]=now();
            if(me==0)relay(owner,sample);
        }else if(me==0){
            if(type!=READY)throw new IOException();
            boolean v=d.readBoolean();
            if(mode==ROOM && ready[l.slot]!=v){ready[l.slot]=v;broadcastRoster();}
        }else if(type==ROSTER){
            for(int i=0;i<4;i++){
                String n=d.readUTF();if(!n.isEmpty() && !valid(n))throw new IOException();
                names[i]=n.isEmpty()?null:n;ready[i]=d.readBoolean();
                if(names[i]==null)latest[i]=null;
            }
            if(names[0]==null || !nick.equals(names[me]))throw new IOException();
        }else if(type==START && mode==ROOM){
            int e=d.readInt(),a=d.readUnsignedByte();
            if(a<1 || a>4 || e<=epoch)throw new IOException();
            epoch=e;chapter=a;resetFrames();mode=PLAY;
        }else if(type==MENU && mode==PLAY && d.readInt()==epoch){
            chapter=0;resetFrames();Arrays.fill(ready,false);mode=ROOM;
        }else throw new IOException();
    }
    static void quiet(Closeable c){if(c!=null)try{c.close();}catch(Exception ignored){}}
    synchronized void drop(Link l){
        if(links[l.slot]!=l)return;
        links[l.slot]=null;names[l.slot]=null;ready[l.slot]=false;latest[l.slot]=null;
        if(me==0 && mode!=ENDED)broadcastRoster();else end("Соединение с хостом закрыто");
    }
    synchronized void end(String why){
        if(mode==ENDED)return;
        note=why;mode=ENDED;quiet(server);quiet(udp);quiet(connecting);
        for(Link l:links)if(l!=null)l.shutdown();
    }
    public void close(){end("");}
    final class Link{
        int slot;
        final Socket socket;
        final DataInputStream in;
        final DataOutputStream out;
        volatile boolean closed;
        final BlockingQueue<byte[]> ctrl=new LinkedBlockingQueue<>(48);
        final byte[][] pending=new byte[4][];
        final Semaphore wake=new Semaphore(0);
        Link(Socket s)throws IOException{
            socket=s;s.setTcpNoDelay(true);s.setSoTimeout(6000);
            in=new DataInputStream(new BufferedInputStream(s.getInputStream()));
            out=new DataOutputStream(new BufferedOutputStream(s.getOutputStream()));
        }
        void send(byte[] bytes){if(!ctrl.offer(bytes))shutdown();signal();}
        void signal(){if(wake.availablePermits()==0)wake.release();}
        void sample(int index,byte[] bytes){synchronized(pending){pending[index]=bytes;}signal();}
        DataInputStream read()throws IOException{
            int n=in.readInt();if(n<1 || n>MAX+6)throw new IOException();
            byte[] data=new byte[n];in.readFully(data);return new DataInputStream(new ByteArrayInputStream(data));
        }
        void write(byte[] bytes)throws IOException{out.writeInt(bytes.length);out.write(bytes);out.flush();}
        void shutdown(){closed=true;quiet(socket);signal();}
        void launch(){
            run("приём",()->{
                try{socket.setSoTimeout(12500);while(!closed)received(this,read());}
                catch(Exception ignored){}finally{shutdown();drop(this);}
            });
            run("передача",()->{
                try{
                    while(!closed){
                        if(!wake.tryAcquire(1800,TimeUnit.MILLISECONDS))write(new byte[]{PING});
                        byte[] c;while((c=ctrl.poll())!=null)write(c);
                        for(int i=0;i<4;i++){
                            synchronized(pending){c=pending[i];pending[i]=null;}
                            if(c!=null)write(c);
                        }
                    }
                }catch(Exception ignored){}finally{shutdown();drop(this);}
            });
        }
    }
}
