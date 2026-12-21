package com.ytdlppro.app

import org.junit.Assert.assertEquals
import org.junit.Assert.assertFalse
import org.junit.Assert.assertNull
import org.junit.Assert.assertTrue
import org.junit.Test

class UtilsTest {

    @Test
    fun extractUrl_findsLinkInsideSharedText() {
        assertEquals(
            "https://youtu.be/abc123?si=x",
            extractUrl("شاهد هذا الفيديو https://youtu.be/abc123?si=x.")
        )
    }

    @Test
    fun extractUrl_returnsNullWithoutLink() {
        assertNull(extractUrl("لا يوجد رابط هنا"))
    }

    @Test
    fun isHttpUrl_acceptsOnlyHttpAndHttps() {
        assertTrue(isHttpUrl("https://example.com/watch?v=1"))
        assertTrue(isHttpUrl("  http://example.com  "))
        assertFalse(isHttpUrl("ftp://example.com"))
        assertFalse(isHttpUrl("--exec rm"))
        assertFalse(isHttpUrl("https://a b"))
    }

    @Test
    fun itemRanges_roundTrip() {
        val set = setOf(1, 2, 3, 5, 7, 8)
        assertEquals("1-3,5,7-8", toItemRanges(set))
        assertEquals(set, parseItemRanges("1-3,5,7-8"))
        assertEquals("", toItemRanges(emptySet()))
    }

    @Test
    fun parseItemRanges_ignoresGarbage() {
        assertEquals(setOf(5), parseItemRanges("a,5,3-1,,x-y"))
    }

    @Test
    fun sanitizeFolder_stripsForbiddenCharacters() {
        assertEquals("MyFolder", sanitizeFolder("My/Folder:*?"))
        assertEquals("YtDlpPro", sanitizeFolder(".."))
        assertEquals("YtDlpPro", sanitizeFolder("   "))
        assertEquals(40, sanitizeFolder("a".repeat(100)).length)
    }

    @Test
    fun sanitizeLangs_validatesCharset() {
        assertEquals("ar.*,en.*", sanitizeLangs("ar.*, en.*"))
        assertEquals(DEFAULT_SUB_LANGS, sanitizeLangs("bad lang;rm"))
        assertEquals(DEFAULT_SUB_LANGS, sanitizeLangs(""))
    }

    @Test
    fun formatDuration_formatsClock() {
        assertEquals("", formatDuration(0))
        assertEquals("1:05", formatDuration(65))
        assertEquals("1:01:01", formatDuration(3661))
    }

    @Test
    fun formatSize_formatsMegaAndGiga() {
        assertEquals("", formatSize(0))
        assertEquals("5 MB", formatSize(5L * 1024 * 1024))
        assertEquals("1.5 GB", formatSize(1536L * 1024 * 1024))
    }
}
