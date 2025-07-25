#ifndef LANGUAGE_TABLE_H
#define LANGUAGE_TABLE_H

#include "btree.h"
#include "hash_table.h"
#include "input.h"
#include "input_types.h"
#include "llist.h"
#include "unicode_string.h"

struct CaptionParserMode
{
  bool writing;
  int ifdepth;
  int writingStopDepth;
  int inOffset, outOffset;
  InputMode mood;

  CaptionParserMode()
    : writing(true),
      ifdepth(0),
      writingStopDepth(0),
      inOffset(0),
      outOffset(0)
  {
    if (g_inputManager)
      mood = g_inputManager->getInputMode();
  }
};

class LangPhrase
{
  public:
    char* m_key;			// malloced. The name used as an ID
    UnicodeString m_string;		// malloced. This bit is different for each language

    LangPhrase();
    ~LangPhrase();
};

class LangTable
{
  LangPhrase m_notFound;
  BTree<LangPhrase*> m_phrasesRaw;
  HashTable<UnicodeString*>* m_phrasesKbd;
  HashTable<UnicodeString*>* m_phrasesXin;
  bool m_loadedUnicodeFile;

  bool specific_key_exists(const char* _key, InputMode _mood);
  bool RawDoesPhraseExist(const char* _key);
  HashTable<UnicodeString*>* GetCurrentTable();
  HashTable<UnicodeString*>* GetCurrentTable(InputMode _mood);

  void RebuildTable(HashTable<UnicodeString*>* _phrases, InputMode _mood);

  public:
    LangTable(const char* _filename);
    ~LangTable();

    void ParseLanguageFile(const char* _filename);
    void RebuildTables();

    bool DoesPhraseExist(const char* _key);
    const UnicodeString& LookupPhrase(const char* _key);

    const UnicodeString& RawLookupPhrase(const char* _key);

    bool RawDoesPhraseExist(const char* _key, InputMode _mood);
    const UnicodeString& RawLookupPhrase(const char* _key, InputMode _mood);

    DArray<LangPhrase*>* GetPhraseList();

    void TestAgainstEnglish();
    void ReplaceStringFlag(char flag, char* string, char* subject);

    bool ReadUnicode();

    bool buildCaption(const UnicodeString& _baseString, UnicodeString& _dest);
    bool buildCaption(const UnicodeString& _baseString, UnicodeString& _dest, InputMode _mood);
    bool buildCaption(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
    bool buildPhrase(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
    bool consumeMarker(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
    bool consumeKeyMarker(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
    bool consumeOtherMarker(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
    bool consumeIfMarker(const UnicodeString& _baseString, UnicodeString& _dest, CaptionParserMode& _mode);
};

LList<char*>* WordWrapText(const char* _string, float _linewidth, float _fontWidth, bool _wrapToWindow = true);

LList<UnicodeString*>* WordWrapText(const UnicodeString& _string, float _linewidth, float _fontWidth, bool _wrapToWindow = true,
                                    bool _forceWrap = false);

#define LANGUAGEPHRASE(x)       g_app->m_langTable->LookupPhrase(x)
#define ISLANGUAGEPHRASE(x)     g_app->m_langTable->DoesPhraseExist(x)
#define ISLANGUAGEPHRASE_ANY(x) g_app->m_langTable->DoesPhraseExist(x)

#define RAWLANGUAGEPHRASE(x)           g_app->m_langTable->RawLookupPhrase(x)
//#define MOODYLANGUAGEPHRASE(x,y)       g_app->m_langTable->RawLookupPhrase((x),(y))
//#define MOODYISLANGUAGEPHRASE(x,y)     g_app->m_langTable->RawDoesPhraseExist((x),(y))

#endif
