namespace UnifiedAppUI.Domain.Localization;

public static class LocalizedText
{
    public static string Resolve(
        IReadOnlyDictionary<string, string> values,
        string locale,
        string fallbackLocale = "en-US")
    {
        if (values.TryGetValue(locale, out var exact) && !string.IsNullOrWhiteSpace(exact))
        {
            return exact;
        }

        var language = locale.Split('-', 2)[0];
        var languageMatch = values.FirstOrDefault(pair =>
            pair.Key.StartsWith(language + "-", StringComparison.OrdinalIgnoreCase) &&
            !string.IsNullOrWhiteSpace(pair.Value));
        if (!string.IsNullOrWhiteSpace(languageMatch.Value))
        {
            return languageMatch.Value;
        }

        if (values.TryGetValue(fallbackLocale, out var fallback) && !string.IsNullOrWhiteSpace(fallback))
        {
            return fallback;
        }

        return values.Values.FirstOrDefault(value => !string.IsNullOrWhiteSpace(value)) ?? string.Empty;
    }
}
