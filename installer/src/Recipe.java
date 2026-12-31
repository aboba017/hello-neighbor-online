package lan.installer;

import java.io.*;
import java.security.*;
import java.util.Arrays;

/** Streaming reconstruction. The recipe contains only forward offsets,
 * the mod and ZIP/signing metadata. No file names or paths are executed. */
public final class Recipe {
    public interface Progress { void update(int percent); }
    private final DataInputStream recipe;
    private final byte[] base=new byte[32], result=new byte[32];
    private final int inputLength, outputLength;
    private final byte[] buffer=new byte[256*1024];

    public Recipe(InputStream stream) throws IOException {
        recipe=new DataInputStream(new BufferedInputStream(stream));
        if(recipe.readInt()!=0x484e5001)throw new IOException("Unknown recipe");
        inputLength=recipe.readInt();outputLength=recipe.readInt();
        recipe.readFully(base);recipe.readFully(result);
        if(inputLength<=0 || outputLength<=0)throw new IOException("Invalid sizes");
    }
    private void copy(InputStream src, OutputStream dst,int count)throws IOException{
        while(count>0){
            int n=src.read(buffer,0,Math.min(buffer.length,count));
            if(n<=0)throw new EOFException("Incomplete APK");
            if(dst!=null)dst.write(buffer,0,n);
            count-=n;
        }
    }
    public void verify(InputStream src, Progress progress)throws IOException,GeneralSecurityException{
        if(src==null)throw new IOException("Could not open source");
        MessageDigest sha=MessageDigest.getInstance("SHA-256");
        int count=0,n;
        while((n=src.read(buffer))>0){
            if(n>inputLength-count)throw new IOException("Wrong size");
            count+=n;sha.update(buffer,0,n);progress.update((int)(100L*count/inputLength));
        }
        if(count!=inputLength || !Arrays.equals(base,sha.digest()))throw new IOException("Wrong source APK");
    }
    public void apply(InputStream src,OutputStream output,Progress progress)throws IOException,GeneralSecurityException{
        if(src==null || output==null)throw new IOException("File unavailable");
        MessageDigest sha=MessageDigest.getInstance("SHA-256");
        OutputStream dst=new DigestOutputStream(output,sha);
        int input=0,total=0;
        for(;;){
            int op=recipe.readInt();
            if(op==0)break;
            if(op==Integer.MIN_VALUE || Math.abs(op)>outputLength-total)throw new IOException("Bad size");
            if(op<0){
                copy(recipe,dst,-op);total-=op;
            }else{
                int offset=recipe.readInt();
                if(offset<input || offset>inputLength-op)throw new IOException("Bad range");
                copy(src,null,offset-input);input=offset;
                while(op>0){
                    int n=Math.min(op,1024*1024);
                    copy(src,dst,n);op-=n;input+=n;total+=n;
                    progress.update((int)(100L*total/outputLength));
                }
            }
        }
        dst.flush();
        if(total!=outputLength || recipe.read()!=-1 || !Arrays.equals(result,sha.digest()))
            throw new IOException("Incomplete or corrupt output");
    }
}
