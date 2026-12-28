# Turns the addresses of a player's crash report into functions and lines.
#   powershell -ExecutionPolicy Bypass -File packaging\find_line.ps1 -Report crash_....txt [-Folder <dir>]
# The folder holds the nightshift.exe and nightshift.pdb of the very build the player has, so keep
# both of every version that is given out. The default is the release build as it is now.
param([Parameter(Mandatory)][string]$Report, [string]$Folder)
$ErrorActionPreference = 'Stop'
if (-not $Folder) { $Folder = Join-Path $PSScriptRoot '..\build\windows-release\Release' }

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class Symbols {
    [StructLayout(LayoutKind.Sequential)]
    public struct Line { public uint Size; public IntPtr Key; public uint Number; public IntPtr File; public ulong Address; }
    [DllImport("dbghelp.dll")] public static extern uint SymSetOptions(uint options);
    [DllImport("dbghelp.dll", CharSet = CharSet.Ansi)] public static extern bool SymInitialize(IntPtr process, string path, bool invade);
    [DllImport("dbghelp.dll", CharSet = CharSet.Ansi)] public static extern ulong SymLoadModuleEx(IntPtr process, IntPtr file, string image, string module, ulong at, uint size, IntPtr data, uint flags);
    [DllImport("dbghelp.dll")] public static extern bool SymFromAddr(IntPtr process, ulong address, out ulong offset, IntPtr symbol);
    [DllImport("dbghelp.dll")] public static extern bool SymGetLineFromAddr64(IntPtr process, ulong address, out uint offset, ref Line line);
    public static string Find(ulong address) {
        IntPtr me = new IntPtr(1);
        const int head = 88, most = 1024; // SYMBOL_INFO, with its name at byte 84
        IntPtr symbol = Marshal.AllocHGlobal(head + most);
        try {
            for (int i = 0; i < head + most; i++) Marshal.WriteByte(symbol, i, 0);
            Marshal.WriteInt32(symbol, 0, head);
            Marshal.WriteInt32(symbol, 80, most);
            ulong offset;
            if (!SymFromAddr(me, address, out offset, symbol)) return "?";
            string found = Marshal.PtrToStringAnsi(IntPtr.Add(symbol, 84));
            Line line = new Line();
            line.Size = (uint)Marshal.SizeOf(typeof(Line));
            uint column;
            if (SymGetLineFromAddr64(me, address, out column, ref line)) found += "  " + Marshal.PtrToStringAnsi(line.File) + ":" + line.Number;
            return found;
        } finally { Marshal.FreeHGlobal(symbol); }
    }
}
'@

$Folder = (Resolve-Path -LiteralPath $Folder).Path
if (-not (Test-Path -LiteralPath (Join-Path $Folder 'nightshift.pdb'))) { throw "No nightshift.pdb in $Folder" }
$base = [uint64]0x140000000
$null = [Symbols]::SymSetOptions(0x12) # plain names, lines
$null = [Symbols]::SymInitialize([IntPtr]1, $Folder, $false)
if ([Symbols]::SymLoadModuleEx([IntPtr]1, [IntPtr]::Zero, (Join-Path $Folder 'nightshift.exe'), $null, $base, 0, [IntPtr]::Zero, 0) -eq 0) { throw 'Could not load the symbols' }
foreach ($line in Get-Content -LiteralPath $Report -Encoding UTF8) {
    if ($line -match '^(\s*\d+\s+|At: )nightshift\.exe\+0x([0-9a-f]+)') {
        Write-Output ($Matches[0] + '  ' + [Symbols]::Find($base + [Convert]::ToUInt64($Matches[2], 16)))
    }
    else { Write-Output $line }
}
