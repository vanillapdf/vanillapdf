using System;
using System.Runtime.InteropServices;

internal static class Program
{
    [DllImport("libvanillapdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern uint LibraryInfo_GetVersionMajor(out int result);

    [DllImport("libvanillapdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern uint LibraryInfo_GetVersionMinor(out int result);

    [DllImport("libvanillapdf", CallingConvention = CallingConvention.Cdecl)]
    private static extern uint LibraryInfo_GetVersionPatch(out int result);

    private static int Main()
    {
        int major;
        int minor;
        int patch;

        if (LibraryInfo_GetVersionMajor(out major) != 0
            || LibraryInfo_GetVersionMinor(out minor) != 0
            || LibraryInfo_GetVersionPatch(out patch) != 0)
        {
            Console.Error.WriteLine("Could not read the library version");
            return 1;
        }

        Console.WriteLine($"vanillapdf {major}.{minor}.{patch}");
        return 0;
    }
}
