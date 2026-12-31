import com.jpexs.decompiler.flash.*; import com.jpexs.decompiler.flash.tags.base.*; import com.jpexs.decompiler.flash.exporters.commonshape.*; import com.jpexs.helpers.SerializableImage;
import java.io.*; import java.awt.image.*; import java.util.*;
// jobs file lines: id ratio frame scale x0 y0(twips) w h(px out) ; output raw BGRA premultiplied concatenated, after SS box downsample
public class Render { static int V=Integer.getInteger("sv",1); public static void main(String[] a) throws Exception {
  SWF swf=new SWF(new BufferedInputStream(new FileInputStream(a[0])),false);
  BufferedReader r=new BufferedReader(new FileReader(a[1])); DataOutputStream o=new DataOutputStream(new BufferedOutputStream(new FileOutputStream(a[2]),1<<20)); String l; int n=0;
  while((l=r.readLine())!=null){ String[] f=l.split(" "); int id=Integer.parseInt(f[0]),ratio=Integer.parseInt(f[1]),fr=Integer.parseInt(f[2]); double sc=Double.parseDouble(f[3]),x0=Double.parseDouble(f[4]),y0=Double.parseDouble(f[5]); int w=Integer.parseInt(f[6]),h=Integer.parseInt(f[7]);
    int SS=w*(long)h>120000?3:4; double z=sc*SS; byte[] out=new byte[w*h*4];
    try{ DrawableTag t=(DrawableTag)swf.getCharacter(id);
      SerializableImage img=new SerializableImage(w*SS,h*SS,SerializableImage.TYPE_INT_ARGB_PRE); img.fillTransparent();
      Matrix m=Matrix.getTranslateInstance(-x0*z,-y0*z); m=m.concatenate(Matrix.getScaleInstance(z)); 
      ExportRectangle er=new ExportRectangle(x0,y0,x0+w*20/sc,y0+h*20/sc);
      t.toImage(fr,0,ratio,new RenderContext(),img,img,false,m,V==1?new Matrix():V==2?Matrix.getScaleInstance(1/z):m,m,m,null,V==3?1:z,false,er,er,true,0,0,true,1);
      int[] px=((DataBufferInt)img.getBufferedImage().getRaster().getDataBuffer()).getData(); int W=w*SS,d=SS*SS;
      for(int y=0;y<h;y++)for(int x=0;x<w;x++){ int A=0,R=0,G=0,B=0; for(int j=0;j<SS;j++){int p=(y*SS+j)*W+x*SS; for(int i=0;i<SS;i++){int c=px[p+i]; A+=c>>>24;R+=c>>16&255;G+=c>>8&255;B+=c&255;}}
        int q=(y*w+x)*4; out[q]=(byte)((R+d/2)/d);out[q+1]=(byte)((G+d/2)/d);out[q+2]=(byte)((B+d/2)/d);out[q+3]=(byte)((A+d/2)/d);}
    }catch(Throwable e){System.err.println("FAIL "+l+" "+e);}
    o.write(out); if(++n%500==0)System.err.println(n); }
  o.close(); System.exit(0);} }
