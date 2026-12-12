Dim WSHShell
Set WSHShell = WScript.CreateObject("WScript.Shell")

' Toggle Windows app mode between light and dark.
' AppsUseLightTheme: 1 = light, 0 = dark (may be absent on a fresh install, defaults to light).
Dim current
On Error Resume Next
current = WSHShell.RegRead("HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme")
If Err.Number <> 0 Then current = 1
On Error GoTo 0

If current = 1 Then
    WSHShell.RegWrite "HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme", 0, "REG_DWORD"
Else
    WSHShell.RegWrite "HKCU\Software\Microsoft\Windows\CurrentVersion\Themes\Personalize\AppsUseLightTheme", 1, "REG_DWORD"
End If

Set WSHShell = Nothing
WScript.Quit(0)
