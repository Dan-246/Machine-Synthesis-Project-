import java.io.File;
import java.lang.reflect.Method;
import java.net.URL;
import java.net.URLClassLoader;

// Windows の joyGetPosEx を Processing 4 付属の JNA で呼ぶ。
class WinPad {
  private final Object poll;
  private final Method invokeInt;
  private final int[] info = new int[13]; // JOYINFOEX (13 DWORDs)
  int x, y, buttons;

  WinPad() throws Exception {
    File mode = new File("C:/Program Files/Processing/app/resources/modes/java/mode");
    File[] jars = mode.listFiles((dir, name) -> name.matches("jna-[0-9.]+[.]jar"));
    if (jars == null || jars.length == 0)
      throw new Exception("Check Processing path in WinPad.java");
    URLClassLoader loader = new URLClassLoader(new URL[]{jars[0].toURI().toURL()});
    Class<?> fn = loader.loadClass("com.sun.jna.Function");
    poll = fn.getMethod("getFunction", String.class, String.class)
             .invoke(null, "winmm", "joyGetPosEx");
    invokeInt = fn.getMethod("invokeInt", Object[].class);
  }

  boolean read(int id) throws Exception {
    info[0] = 52;
    info[1] = 0xff; // JOY_RETURNALL
    int result = (Integer)invokeInt.invoke(poll, (Object)new Object[]{id, info});
    if (result != 0) return false;
    x = info[2];
    y = info[3];
    buttons = info[8];
    return true;
  }
}
