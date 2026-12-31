import lan.installer.Recipe;
import java.io.*;

public class RecipeTest {
    public static void main(String[] args)throws Exception{
        Recipe.Progress quiet=percent->{};
        try(InputStream plan=new FileInputStream(args[0])){
            Recipe patch=new Recipe(plan);
            try{
                patch.verify(new ByteArrayInputStream(new byte[64]),quiet);
                throw new AssertionError("Mismatched source accepted");
            }catch(IOException expected){}
            try(InputStream input=new FileInputStream(args[1])){
                patch.verify(input,quiet);
            }
            try(InputStream input=new FileInputStream(args[1])){
                patch.apply(input,new OutputStream(){
                    @Override public void write(int b){}
                    @Override public void write(byte[] b,int off,int len){}
                },quiet);
            }
        }
        System.out.println("RESULT PASS  wrong source refused and complete reconstructed APK verified");
    }
}
