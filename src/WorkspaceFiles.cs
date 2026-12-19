using System;
using System.IO;
using System.Text;

namespace QuickNoteDesktop
{
    internal static class WorkspaceFiles
    {
        internal static string Prepare(string parent, string legacy)
        {
            var dir = Path.Combine(parent, "Workspace");
            if (Directory.Exists(dir))
                return dir;
            // Publish the directory only after every legacy file has copied successfully.
            var stage = Directory.CreateDirectory(Path.Combine(parent, ".QuickNote-" + Guid.NewGuid().ToString("N"))).FullName;
            if (Directory.Exists(legacy))
            {
                foreach (var file in Directory.GetFiles(legacy))
                {
                    var n = Path.GetFileName(file);
                    if (n.Equals("QuickNote.ini", StringComparison.OrdinalIgnoreCase) || Path.GetExtension(n).Equals(".txt", StringComparison.OrdinalIgnoreCase))
                        File.Copy(file, Path.Combine(stage, n));
                }
            }

            Directory.Move(stage, dir);
            return dir;
        }

        // Write in the target directory so replacement never crosses volumes.
        internal static void Write(string path, string content, Encoding encoding)
        {
            string temporary = Path.Combine(Path.GetDirectoryName(path), Guid.NewGuid().ToString("N") + ".tmp");
            try
            {
                File.WriteAllText(temporary, content, encoding);
                if (File.Exists(path))
                    File.Replace(temporary, path, null);
                else
                    File.Move(temporary, path);
            }
            finally
            {
                try { File.Delete(temporary); }
                catch (IOException) { /* Leave a locked temporary file for recovery. */ }
                catch (UnauthorizedAccessException) { /* Preserve the original error. */ }
            }
        }
    }
}
