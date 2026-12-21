package com.yuri.onscripter;

final class HistoryText {
    private HistoryText() {}

    static String formatPage(String page) {
        StringBuilder result = new StringBuilder(page.length());
        boolean paragraphBreak = false;
        for (String line : page.split("\r\n|\r|\n", -1)) {
            String text = trimLine(line);
            if (text.isEmpty()) {
                paragraphBreak = result.length() > 0;
                continue;
            }
            if (result.length() > 0) {
                result.append(paragraphBreak ? "\n\n" : "\n");
            }
            result.append(text);
            paragraphBreak = false;
        }
        return result.toString();
    }

    private static String trimLine(String line) {
        int start = 0;
        int end = line.length();
        while (start < end && isLayoutSpace(line.charAt(start))) start++;
        while (end > start && isLayoutSpace(line.charAt(end - 1))) end--;
        return line.substring(start, end);
    }

    private static boolean isLayoutSpace(char character) {
        return Character.isWhitespace(character) || Character.isSpaceChar(character);
    }
}
