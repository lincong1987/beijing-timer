$ErrorActionPreference = 'Stop'
Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public class Win32Rect {
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern IntPtr FindWindow(string cls, string title);
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr hWnd, out RECT rect);
    [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint pid);
    [DllImport("user32.dll", CharSet=CharSet.Unicode)] public static extern int GetClassName(IntPtr hWnd, System.Text.StringBuilder name, int max);
    [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc cb, IntPtr param);
    public delegate bool EnumProc(IntPtr hWnd, IntPtr param);
}
"@

$tray = [Win32Rect]::FindWindow('Shell_TrayWnd', $null)
$t = New-Object Win32Rect+RECT
[void][Win32Rect]::GetWindowRect($tray, [ref]$t)
"TASKBAR: ($($t.Left),$($t.Top))-($($t.Right),$($t.Bottom))"

$proc = Get-Process BeijingClock -ErrorAction Stop
"PID: $($proc.Id)"

$found = New-Object System.Collections.Generic.List[string]
$callback = [Win32Rect+EnumProc]{
    param($hwnd, $param)
    $pidOut = 0
    [void][Win32Rect]::GetWindowThreadProcessId($hwnd, [ref]$pidOut)
    if ($pidOut -eq $proc.Id -and [Win32Rect]::IsWindowVisible($hwnd)) {
        $r = New-Object Win32Rect+RECT
        [void][Win32Rect]::GetWindowRect($hwnd, [ref]$r)
        $sb = New-Object System.Text.StringBuilder 128
        [void][Win32Rect]::GetClassName($hwnd, $sb, 128)
        $found.Add("$($sb.ToString()): ($($r.Left),$($r.Top))-($($r.Right),$($r.Bottom)) size=$($r.Right-$r.Left)x$($r.Bottom-$r.Top)")
    }
    return $true
}
[void][Win32Rect]::EnumWindows($callback, [IntPtr]::Zero)
$found

Add-Type -AssemblyName UIAutomationClient
$trayEl = [System.Windows.Automation.AutomationElement]::FromHandle($tray)
$cond = New-Object System.Windows.Automation.PropertyCondition([System.Windows.Automation.AutomationElement]::ClassNameProperty, 'SystemTray.OmniButton')
$els = $trayEl.FindAll([System.Windows.Automation.TreeScope]::Descendants, $cond)
"OMNI COUNT: $($els.Count)"
foreach ($el in $els) {
    $r = $el.Current.BoundingRectangle
    "  $([math]::Round($r.X)),$([math]::Round($r.Y)) $([math]::Round($r.Width))x$([math]::Round($r.Height)) name='$($el.Current.Name)'"
}
