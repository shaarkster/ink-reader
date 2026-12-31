// Word lists of one's own for the small reader, laid out as the Newton's ROM has Apple's (SmallReader.cpp). For a computer: readsmall and
// the tests. None of Apple's words are here.
#ifndef __WORDLISTS_H
#define __WORDLISTS_H
#include "SmallReader.h"
#include <map>
#include <math.h>
#include <stdlib.h>
#include <string>
#include <vector>

struct WordLists
{
	std::vector<uint8_t> fBytes[kRomLists];
	SmallWords fWords;

	// `frequent`: a class of 1 to 3 with each word
	WordLists(const std::map<std::string, int>& listed, const std::map<std::string, int>& more, const std::map<std::string, int>& frequent)
	{
		const std::map<std::string, int>* const all[kRomLists] = { &listed, &more, &frequent };
		fWords.fLists[kUserList] = nullptr;
		for (int i = 0; i < kRomLists; i++)
		{
			fBytes[i] = { 'a', (uint8_t) (i == 2 ? 0x17 : 0x07) };
			const std::vector<uint8_t> tree = Tree(*all[i], "", i == 2);
			fBytes[i].insert(fBytes[i].end(), tree.begin(), tree.end());
			fWords.fLists[i] = fBytes[i].data();
		}
	}
	WordLists(const WordLists&) = delete;

	// the user's own list (the Newton's dictionary 31): its byte with each word says capitals, not how common
	static std::vector<uint8_t> UserList(const std::map<std::string, int>& words)
	{
		std::vector<uint8_t> out = { 'a', 0x1f };
		const std::vector<uint8_t> tree = Tree(words, "", true);
		out.insert(out.end(), tree.begin(), tree.end());
		return out;
	}

private:
	static std::vector<uint8_t> Tree(const std::map<std::string, int>& words, const std::string& so, bool classes)
	{
		std::vector<uint8_t> out;
		std::string letters;
		for (auto w = words.lower_bound(so); w != words.end() && w->first.compare(0, so.size(), so) == 0; ++w)		// (in order: a letter's words together)
			if (w->first.size() > so.size() && (letters.empty() || letters.back() != w->first[so.size()]))
				letters += w->first[so.size()];
		if (letters.empty() && so.empty())
			return { 0, 0x20 };				// (an empty list)
		for (size_t i = 0; i < letters.size(); i++)
		{
			const auto word = words.find(so + letters[i]);
			const std::vector<uint8_t> after = Tree(words, so + letters[i], classes);
			const size_t n = after.size();
			const int way = i + 1 == letters.size() ? 0 : n < 16 ? 1 : n < 4096 ? 2 : 3;
			const size_t high = way == 0 ? 0 : way == 1 ? n : way == 2 ? n >> 8 : n >> 24;
			out.push_back((uint8_t) letters[i]);
			out.push_back((uint8_t) (way << 6 | (n == 0 ? 0x20 : 0) | (word != words.end() ? 0x10 : 0) | (int) high));
			for (int shift = way == 3 ? 16 : way == 2 ? 0 : -8; shift >= 0; shift -= 8)
				out.push_back((uint8_t) (n >> shift));
			if (word != words.end() && classes)
				out.push_back((uint8_t) word->second);
			out.insert(out.end(), after.begin(), after.end());
		}
		return out;
	}
};

// The full-size reader's word list (tools/full_words.py): "word<TAB>bonus" lines in small letters, "word" alone where it is 0, and last
// "<TAB>count". The ROM's way of writing has room for no bonus but 0, 1.5, 3 and 4.5.
// ==> 0; or the line that is wrong, *why saying how
static inline long
WordsOfText(const std::string& text, std::map<std::string, int>* listed, std::map<std::string, int>* frequent, const char** why)
{
	long line = 0;
	bool whole = false;
	for (size_t at = 0, end; at < text.size(); at = end + 1)
	{
		line++;
		end = text.find('\n', at);
		if (end == std::string::npos || whole)
			return *why = whole ? "more after the count" : "cut short", line;
		std::string word = text.substr(at, end - at);
		const size_t tab = word.find('\t');
		double number = 0;
		if (tab != std::string::npos)
		{
			const std::string digits = word.substr(tab + 1);
			char* after;
			number = strtod(digits.c_str(), &after);
			if (digits.empty() || after != digits.c_str() + digits.size())
				return *why = "no number after the tab", line;
			word.resize(tab);
		}
		if (word.empty())
		{
			whole = tab != std::string::npos && line > 1 && number == (double) (line - 1);
			if (!whole)
				return *why = "not the number of words there are", line;
			continue;
		}
		for (const char c : word)
			if (c < ' ' || c > '~' || (c >= 'A' && c <= 'Z'))
				return *why = "not a word in small letters", line;
		if (word.size() > 67)
			return *why = "too long a word", line;
		const double size = number / 1.5;
		if (!(size >= 0 && size <= 3) || size != floor(size))
			return *why = "a bonus other than 0, 1.5, 3 or 4.5", line;
		if (listed->count(word) != 0 || frequent->count(word) != 0)
			return *why = "a word given before", line;
		(size > 0 ? frequent : listed)->emplace(word, (int) size);
	}
	return whole ? 0 : (*why = "no count of the words at the end", line + 1);
}
#endif
