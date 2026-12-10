using System;
using System.IO;
using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public static class PlasmaBuildRuntimeFiles
{
    public static string GetManifestDirectory(BuildContext context)
    {
        return Path.Combine(context.ProjectRoot, "Intermediate", "PlasmaBuild", "RuntimeFiles",
            $"{context.Platform}_{context.Configuration}", context.Architecture.ToString());
    }

    public static void Add(ModuleRules rules, BuildContext context, string sourceRelativePath, string targetFileName = null)
    {
        if (context.Platform != TargetPlatform.Windows && context.Platform != TargetPlatform.Linux && context.Platform != TargetPlatform.Mac)
        {
            return;
        }

        var source = Path.Combine(context.ProjectRoot, sourceRelativePath);
        if (!File.Exists(source))
        {
            throw new FileNotFoundException($"Missing runtime file dependency '{sourceRelativePath}'.", source);
        }

        var targetName = string.IsNullOrWhiteSpace(targetFileName) ? Path.GetFileName(source) : targetFileName;
        var targetDir = Path.Combine(context.ProjectRoot, "Binaries", $"{context.Platform}_{context.Configuration}");
        Directory.CreateDirectory(targetDir);
        CopyIfDifferent(source, Path.Combine(targetDir, targetName));

        var manifestDir = GetManifestDirectory(context);
        Directory.CreateDirectory(manifestDir);

        var manifestPath = Path.Combine(manifestDir, $"{rules.Name}.runtimefiles");
        var manifestLine = $"{sourceRelativePath}\t{targetName}";
        var existingLines = File.Exists(manifestPath) ? File.ReadAllLines(manifestPath) : Array.Empty<string>();

        // Keep one source per target, including when repairing an existing manifest with duplicate targets.
        // Do not return early on an exact match: later entries may still overwrite it during staging.
        var rewritten = new System.Collections.Generic.List<string>(existingLines.Length + 1);
        var replaced = false;
        foreach (var line in existingLines)
        {
            var tabIndex = line.LastIndexOf('\t');
            var lineTarget = tabIndex >= 0 ? line.Substring(tabIndex + 1) : line;
            if (string.Equals(lineTarget, targetName, StringComparison.OrdinalIgnoreCase))
            {
                if (!replaced)
                {
                    rewritten.Add(manifestLine);
                    replaced = true;
                }
                continue;
            }

            rewritten.Add(line);
        }

        if (!replaced)
        {
            rewritten.Add(manifestLine);
        }

        File.WriteAllLines(manifestPath, rewritten);
    }

    public static void CopyIfDifferent(string source, string target)
    {
        if (File.Exists(target))
        {
            var sourceInfo = new FileInfo(source);
            var targetInfo = new FileInfo(target);

            // Files from multi-architecture archives often have identical sizes and timestamps. Comparing only
            // metadata can therefore leave an ARM64 DLL in an x64 output directory after switching targets.
            if (sourceInfo.Length == targetInfo.Length && FilesHaveSameContents(source, target))
            {
                return;
            }
        }

        Directory.CreateDirectory(Path.GetDirectoryName(target)!);
        try
        {
            File.Copy(source, target, true);
        }
        catch (IOException) when (File.Exists(target))
        {
        }
    }

    private static bool FilesHaveSameContents(string left, string right)
    {
        using var leftStream = File.OpenRead(left);
        using var rightStream = File.OpenRead(right);
        var leftBuffer = new byte[81920];
        var rightBuffer = new byte[leftBuffer.Length];

        while (true)
        {
            var leftRead = leftStream.Read(leftBuffer, 0, leftBuffer.Length);
            var rightRead = rightStream.Read(rightBuffer, 0, rightBuffer.Length);
            if (leftRead != rightRead)
            {
                return false;
            }
            if (leftRead == 0)
            {
                return true;
            }

            for (var i = 0; i < leftRead; ++i)
            {
                if (leftBuffer[i] != rightBuffer[i])
                {
                    return false;
                }
            }
        }
    }

    /// Records a directory produced by build steps so runtime staging preserves its layout.
    public static void AddGeneratedDirectory(
        ModuleRules rules,
        BuildContext context,
        string sourceRelativeDirectory,
        string targetRelativeDirectory)
    {
        if (context.Platform != TargetPlatform.Windows && context.Platform != TargetPlatform.Linux && context.Platform != TargetPlatform.Mac)
        {
            return;
        }

        var manifestDir = GetManifestDirectory(context);
        Directory.CreateDirectory(manifestDir);

        var manifestPath = Path.Combine(manifestDir, $"{rules.Name}.runtimedirectories");
        var manifestLine = $"{sourceRelativeDirectory}\t{targetRelativeDirectory}";
        var existingLines = File.Exists(manifestPath)
            ? File.ReadAllLines(manifestPath)
            : Array.Empty<string>();

        foreach (var line in existingLines)
        {
            if (line == manifestLine)
            {
                return;
            }
        }

        File.AppendAllLines(manifestPath, new[] { manifestLine });
    }
}
