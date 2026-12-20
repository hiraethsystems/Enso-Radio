package systems.hiraeth.ensoradio

import android.icu.text.Transliterator

/**
 * Names in other scripts spelt in Latin letters, with Android's own ICU
 * transliterator (offline, no library): "Радио МИР" -> "Radio MIR",
 * "拉萨综合广播" -> "la sa zong he guang bo". A spelling, not a
 * translation.
 */
object Latin {
    private val tr: Transliterator? by lazy {
        runCatching { Transliterator.getInstance("Any-Latin; Latin-ASCII") }.getOrNull()
    }

    /** Has a letter from a script other than Latin. */
    fun needs(s: String): Boolean {
        var i = 0
        while (i < s.length) {
            val cp = s.codePointAt(i)
            if (Character.isLetter(cp)) {
                val sc = Character.UnicodeScript.of(cp)
                if (sc != Character.UnicodeScript.LATIN && sc != Character.UnicodeScript.COMMON &&
                    sc != Character.UnicodeScript.INHERITED
                ) return true
            }
            i += Character.charCount(cp)
        }
        return false
    }

    /** The Latin spelling, or "" if there isn't one. */
    fun of(s: String): String =
        tr?.let { t -> runCatching { t.transliterate(s) }.getOrNull() }
            ?.replace(Regex("\\s+"), " ")?.trim()?.takeIf { it.isNotEmpty() && it != s } ?: ""

    /** "Радио МИР (Radio MIR)" when Settings asks for it and the station has
     * no English name of its own. */
    fun decorate(name: String, english: String = ""): String {
        if (!Prefs.latin || english.isNotEmpty() || name.contains(" \u00B7 ") || !needs(name)) return name
        val l = of(name)
        return if (l.isEmpty()) name else "$name ($l)"
    }
}
