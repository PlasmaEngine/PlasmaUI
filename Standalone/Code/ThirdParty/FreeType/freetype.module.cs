using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

public class FreeTypeModule : ModuleRules
{
    public FreeTypeModule(BuildContext context) : base(context)
    {
        Type = ModuleType.ThirdParty;
        SourceDirectory = PlasmaUIRules.ModuleDirectory(context);
        ExportsSymbols = false;

        ConfigureForPlatform(TargetPlatform.Windows, () =>
        {
            PublicIncludePaths.Add("include");

            var architecture = Context.Architecture == TargetArchitecture.X86 ? "x86" :
                Context.Architecture == TargetArchitecture.ARM64 ? "arm64" : "x64";
            var freetypeDirectory = $"{SourceDirectory}/win/{architecture}";
            PublicLibraries.Add($"{freetypeDirectory}/freetype.lib");
            PlasmaBuildRuntimeFiles.Add(this, context, $"{freetypeDirectory}/freetype.dll");
        });

        ConfigureForPlatform(TargetPlatform.Linux, () =>
        {
            PublicIncludePaths.Add("/usr/include/freetype2");
            PublicSystemLibraries.Add("freetype");
        });

        ConfigureForPlatform(TargetPlatform.WebAssembly, () =>
        {
            // Emscripten ships FreeType as a port; the link builds it once into Emscripten's cache.
            PublicIncludePaths.Add("include");
            AdditionalLinkerFlags.Add("-sUSE_FREETYPE=1");
        });

        ConfigureForPlatform(TargetPlatform.Mac, () =>
        {
            PublicIncludePaths.Add("include");
            PublicLibraries.Add($"{SourceDirectory}/mac/arm64/libfreetype.a");
        });

        CppStandard = CppStandard.Cpp20;
        TreatWarningsAsErrors = false;
    }
}
