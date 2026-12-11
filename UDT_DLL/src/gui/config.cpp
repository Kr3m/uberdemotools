#include "core.hpp"

#include <stdlib.h>
#include <stdio.h>


// The subset of XML that .NET's XmlSerializer writes:
// elements with text or child elements. Attributes, comments and the header are skipped.
// The file can be edited by hand or damaged so nothing about it is trusted.

static const int MaxElementDepth = 16;
static const size_t MaxElementCount = 4096;

struct XmlElement
{
	std::string Name;
	std::string Text;
	std::vector<XmlElement> Children;
};

struct XmlParser
{
	explicit XmlParser(const std::string& text) : _text(text), _index(0), _elementCount(0)
	{
	}

	bool ParseDocument(XmlElement& root)
	{
		if(_text.compare(0, 3, "\xEF\xBB\xBF") == 0)
		{
			_index = 3;
		}
		
		return SkipToTag() && ParseElement(root, 0);
	}

private:
	bool Skip(const char* terminator)
	{
		const size_t match = _text.find(terminator, _index);
		if(match == std::string::npos)
		{
			return false;
		}
		_index = match + std::string(terminator).size();

		return true;
	}

	bool IsNext(const char* token) const
	{
		return _text.compare(_index, std::string(token).size(), token) == 0;
	}

	// Moves to the '<' of the next tag that isn't a header or comment.
	bool SkipToTag()
	{
		for(;;)
		{
			_index = _text.find('<', _index);
			if(_index == std::string::npos)
			{
				_index = _text.size();
				return false;
			}
			if(IsNext("<!--"))
			{
				if(!Skip("-->")) return false;
			}
			else if(IsNext("<?"))
			{
				if(!Skip("?>")) return false;
			}
			else
			{
				return true;
			}
		}
	}

	bool ParseElement(XmlElement& element, int depth)
	{
		if(depth >= MaxElementDepth || ++_elementCount > MaxElementCount)
		{
			return false;
		}

		++_index; // '<'
		const size_t nameEnd = _text.find_first_of(" \t\r\n/>", _index);
		const size_t tagEnd = _text.find('>', _index);
		if(nameEnd == std::string::npos || tagEnd == std::string::npos || nameEnd == _index)
		{
			return false;
		}
		element.Name = _text.substr(_index, nameEnd - _index);
		_index = tagEnd + 1;
		if(_text[tagEnd - 1] == '/')
		{
			return true;
		}

		const std::string endTag = "</" + element.Name;
		size_t textStart = _index;
		for(;;)
		{
			if(!SkipToTag())
			{
				return false;
			}
			if(element.Children.empty())
			{
				element.Text += DecodeText(_text.substr(textStart, _index - textStart));
			}
			if(IsNext("</"))
			{
				return IsNext(endTag.c_str()) && Skip(">");
			}
			element.Children.push_back(XmlElement());
			if(!ParseElement(element.Children.back(), depth + 1))
			{
				return false;
			}
			textStart = _index;
		}
	}

	static void AppendUTF8(std::string& output, unsigned long codePoint)
	{
		if(codePoint < 0x80)
		{
			output += (char)codePoint;
		}
		else if(codePoint < 0x800)
		{
			output += (char)(0xC0 | (codePoint >> 6));
			output += (char)(0x80 | (codePoint & 0x3F));
		}
		else if(codePoint < 0x10000)
		{
			output += (char)(0xE0 | (codePoint >> 12));
			output += (char)(0x80 | ((codePoint >> 6) & 0x3F));
			output += (char)(0x80 | (codePoint & 0x3F));
		}
		else
		{
			output += (char)(0xF0 | (codePoint >> 18));
			output += (char)(0x80 | ((codePoint >> 12) & 0x3F));
			output += (char)(0x80 | ((codePoint >> 6) & 0x3F));
			output += (char)(0x80 | (codePoint & 0x3F));
		}
	}

	static std::string DecodeText(const std::string& text)
	{
		std::string output;
		size_t i = 0;
		while(i < text.size())
		{
			const size_t end = text[i] == '&' ? text.find(';', i) : std::string::npos;
			if(end == std::string::npos || end - i > 10)
			{
				output += text[i++];
				continue;
			}

			const std::string name = text.substr(i + 1, end - i - 1);
			if(name == "lt") output += '<';
			else if(name == "gt") output += '>';
			else if(name == "amp") output += '&';
			else if(name == "quot") output += '"';
			else if(name == "apos") output += '\'';
			else if(name.size() > 1 && name[0] == '#')
			{
				const bool hex = name[1] == 'x';
				const unsigned long codePoint = strtoul(name.c_str() + (hex ? 2 : 1), NULL, hex ? 16 : 10);
				if(codePoint > 0 && codePoint <= 0x10FFFF)
				{
					AppendUTF8(output, codePoint);
				}
			}
			else
			{
				output += text[i++];
				continue;
			}
			i = end + 1;
		}

		return output;
	}

	const std::string& _text;
	size_t _index;
	size_t _elementCount;
};

static std::string EncodeText(const std::string& text)
{
	std::string output;
	for(size_t i = 0; i < text.size(); ++i)
	{
		const char c = text[i];
		switch(c)
		{
			case '<': output += "&lt;"; break;
			case '>': output += "&gt;"; break;
			case '&': output += "&amp;"; break;
			case '\r': output += "&#xD;"; break;
			case '\n':
			case '\t': output += c; break;
			default: if((unsigned char)c >= 0x20) output += c; break; // the others aren't valid in XML 1.0
		}
	}

	return output;
}

static void ReadValue(std::string& value, const std::string& text)
{
	value = text;
}

static void ReadValue(bool& value, const std::string& text)
{
	const std::string trimmed = Trim(text);
	if(trimmed == "true" || trimmed == "1") value = true;
	else if(trimmed == "false" || trimmed == "0") value = false;
}

static void ReadValue(int& value, const std::string& text)
{
	const std::string trimmed = Trim(text);
	char* end = NULL;
	const long long number = strtoll(trimmed.c_str(), &end, 10);
	if(!trimmed.empty() && *end == '\0' && number >= -2147483647LL - 1 && number <= 2147483647LL)
	{
		value = (int)number;
	}
}

static void ReadValue(u32& value, const std::string& text)
{
	const std::string trimmed = Trim(text);
	char* end = NULL;
	const long long number = strtoll(trimmed.c_str(), &end, 10);
	if(!trimmed.empty() && *end == '\0' && number >= 0 && number <= 0xFFFFFFFFLL)
	{
		value = (u32)number;
	}
}

static void ReadValue(float& value, const std::string& text)
{
	// The program never calls setlocale so the decimal separator is always the dot, as in XML.
	const std::string trimmed = Trim(text);
	char* end = NULL;
	const double number = strtod(trimmed.c_str(), &end);
	if(!trimmed.empty() && *end == '\0' && number > -1000000.0 && number < 1000000.0)
	{
		value = (float)number;
	}
}

static std::string FormatValue(const std::string& value) { return EncodeText(value); }
static std::string FormatValue(bool value) { return value ? "true" : "false"; }
static std::string FormatValue(int value) { return FormatString("%d", value); }
static std::string FormatValue(u32 value) { return FormatString("%u", value); }
static std::string FormatValue(float value) { return FormatString("%.7g", (double)value); }

static void AppendElement(std::string& output, const char* indent, const char* name, const std::string& value)
{
	output += indent;
	output += "<";
	output += name;
	if(value.empty())
	{
		output += " />\n";
		return;
	}
	output += ">";
	output += value;
	output += "</";
	output += name;
	output += ">\n";
}

bool ParseConfig(Config& config, const std::string& xml)
{
	XmlElement root;
	XmlParser parser(xml);
	if(!parser.ParseDocument(root) || root.Name != "UdtConfig")
	{
		return false;
	}

	for(size_t i = 0; i < root.Children.size(); ++i)
	{
		const XmlElement& element = root.Children[i];
		if(element.Name == "ChatRules")
		{
			config.ChatRules.clear();
			for(size_t j = 0; j < element.Children.size(); ++j)
			{
				if(element.Children[j].Name != "ChatRule")
				{
					continue;
				}

				ChatRule rule;
				const std::vector<XmlElement>& fields = element.Children[j].Children;
				for(size_t k = 0; k < fields.size(); ++k)
				{
					const XmlElement& field = fields[k];
					if(field.Name == "Operator") ReadValue(rule.Operator, field.Text);
					else if(field.Name == "Value") ReadValue(rule.Value, field.Text);
					else if(field.Name == "CaseSensitive") ReadValue(rule.CaseSensitive, field.Text);
					else if(field.Name == "IgnoreColors") ReadValue(rule.IgnoreColors, field.Text);
					else if(field.Name == "SearchTeamMessages") ReadValue(rule.SearchTeamMessages, field.Text);
				}
				config.ChatRules.push_back(rule);
			}
			continue;
		}

#define UDT_GUI_CONFIG_ITEM(Type, Name_, Default) if(element.Name == #Name_) { ReadValue(config.Name_, element.Text); continue; }
		UDT_GUI_CONFIG_LIST(UDT_GUI_CONFIG_ITEM)
#undef UDT_GUI_CONFIG_ITEM
	}

	return true;
}

std::string FormatConfig(const Config& config)
{
	std::string output =
		"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
		"<UdtConfig xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\">\n";

#define UDT_GUI_CONFIG_ITEM(Type, Name, Default) AppendElement(output, "  ", #Name, FormatValue(config.Name));
	UDT_GUI_CONFIG_LIST(UDT_GUI_CONFIG_ITEM)
#undef UDT_GUI_CONFIG_ITEM

	output += "  <ChatRules>\n";
	for(size_t i = 0; i < config.ChatRules.size(); ++i)
	{
		const ChatRule& rule = config.ChatRules[i];
		output += "    <ChatRule>\n";
		AppendElement(output, "      ", "Operator", FormatValue(rule.Operator));
		AppendElement(output, "      ", "Value", FormatValue(rule.Value));
		AppendElement(output, "      ", "CaseSensitive", FormatValue(rule.CaseSensitive));
		AppendElement(output, "      ", "IgnoreColors", FormatValue(rule.IgnoreColors));
		AppendElement(output, "      ", "SearchTeamMessages", FormatValue(rule.SearchTeamMessages));
		output += "    </ChatRule>\n";
	}
	output += "  </ChatRules>\n</UdtConfig>\n";

	return output;
}
