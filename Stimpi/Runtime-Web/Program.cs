using System;
using System.Runtime.InteropServices;

// .NET starts Mono, then hands over to the engine in src/WebMain.cpp
public partial class Program
{
    [DllImport("Stimpi")]
    private static extern int stimpi_web_start();

    public static void Main() => Console.WriteLine(stimpi_web_start() == 0 ? "Engine started" : "Engine failed to start");
}
