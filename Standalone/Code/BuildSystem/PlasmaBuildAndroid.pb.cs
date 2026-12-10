// #pl-version 1

using PlasmaBuild.Core.Configuration;
using PlasmaBuild.Core.Rules;

/// \brief Android compile and link settings that modules share.
///
/// Plasma UI doesn't build for Android yet. This keeps the module rules that call it ready for an Android port: native
/// code is position independent, and libraries are aligned for 16 KB memory pages as Google Play requires.
public static class PlasmaBuildAndroid
{
    private const int PageSizeBytes = 16384;

    public static void ConfigureAndroidModule(ModuleRules rules, BuildContext context)
    {
        if (context.Platform != TargetPlatform.Android)
        {
            return;
        }

        rules.PrivateDefinitions.Add("ANDROID");
        rules.AdditionalCompilerFlags.Add("-fPIC");
        rules.AdditionalLinkerFlags.Add($"-Wl,-z,max-page-size={PageSizeBytes}");
        rules.AdditionalLinkerFlags.Add($"-Wl,-z,common-page-size={PageSizeBytes}");
    }
}
