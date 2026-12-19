namespace QuickNoteDesktop
{
    internal static class TestRunner
    {
        [System.STAThread]
        static int Main()
        {
            return QuickNote.TestMain();
        }
    }
}
