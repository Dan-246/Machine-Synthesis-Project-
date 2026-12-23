$ErrorActionPreference = 'Stop'
$resources = 'C:\Program Files\Processing\app\resources'
$jdk = "$resources\jdk\bin"
$core = (Get-Item "$resources\core\library\core-[0-9]*.jar" | Select-Object -First 1).FullName
$src = "$PSScriptRoot\hori_controller"
$tmp = New-Item -ItemType Directory -Path (Join-Path $env:TEMP ([guid]::NewGuid()))
try {
    # Wrap the sketch for javac without starting Processing, USB polling or UDP.
    $pde = Get-Content "$src\hori_controller.pde" -Raw -Encoding UTF8
    $pde = $pde -replace '(?m)^void ', 'public void '
    $lastImport = $pde.IndexOf(";", $pde.LastIndexOf("import "))
    $java = $pde.Insert($lastImport + 1, "`nimport processing.core.*;`nclass Sketch extends processing.core.PApplet {`n")
    $java += @'

}
class Test {
  static int button(int id) { return 1 << (id - 1); }
  public static void main(String[] args) {
    Sketch c = new Sketch();
    c.updateControls(0, 2000, -2000);
    assert c.x == 512 && c.y == 512 : "dead zone";
    System.out.println("PASS  neutral / dead zone");

    int combo = button(c.CATCH_BUTTON) | button(c.AUTO_BUTTON)
              | button(c.THERMO) | button(c.ARM_UP);
    c.updateControls(combo, 32767, -32768);
    byte[] expected = {2, (byte)128, 1, (byte)128, 1, 10, 1, 1};
    assert java.util.Arrays.equals(c.command(), expected) : "packet";
    System.out.println("PASS  X=640 Y=384 thermo=1 arm=10 catch=1 auto=1");

    for (int i=0; i<25; i++) c.updateControls(combo, 0, 0);
    assert c.arm == 180 && c.autoMode == 1 && c.grip == 1 : "hold";
    c.updateControls(0, 0, 0);
    assert !c.checking : "thermo release";
    c.updateControls(button(c.CATCH_BUTTON) | button(c.AUTO_BUTTON), 0, 0);
    assert c.autoMode == 0 && c.grip == 0 : "second press";
    System.out.println("PASS  hold / release / toggle");

    for (int i=0; i<5; i++) {
      c.updateControls(0, 0, 0);
      c.updateControls(button(c.GEAR_UP), -32768, 32767);
    }
    assert c.x == 0 && c.y == 1023 && c.gear == 4 : "gear";
    System.out.println("PASS  gear=4 X=0 Y=1023");

    c.updateControls(combo, 32767, 32767);
    c.resetPreview();
    assert c.gear == 1 && c.arm == 0 && c.grip == 0 && c.autoMode == 0
        && c.udp == null && !c.live : "preview reset";
    System.out.println("PASS  preview reset / no socket");
    c.arm = 170;
    c.live = true;
    c.updateControls(combo, 32767, 32767);
    c.neutral();
    assert c.x == 512 && c.y == 512 && !c.live && !c.checking
        && c.autoMode == 0 && c.grip == 1 && c.arm == 180 : "stop";
    System.out.println("PASS  stop / hold arm and grip");
  }
}
'@
    [IO.File]::WriteAllText("$tmp\Test.java", $java)
    & "$jdk\javac.exe" -encoding UTF-8 -cp $core -d "$tmp" "$tmp\Test.java" "$src\WinPad.java"
    if ($LASTEXITCODE) { throw 'Compilation failed' }
    & "$jdk\java.exe" -ea -cp "$core;$tmp" Test
    if ($LASTEXITCODE) { throw 'Test failed' }
} finally {
    Get-ChildItem -LiteralPath $tmp.FullName -File | Remove-Item
    Remove-Item -LiteralPath $tmp.FullName
}
