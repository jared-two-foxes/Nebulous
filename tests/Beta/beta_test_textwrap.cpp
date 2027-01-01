#include <Nebulae/Common/Common.h>

#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/File.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>

#include <utf8/checked.h>

#include "gtest/gtest.h"

using namespace Nebulae;

namespace
{

const char* const PANGRAM = "The quick brown fox jumps over the lazy dog!";

class TextWrapFixture : public ::testing::Test
{
protected:
  std::shared_ptr<Font> font;

  void SetUp() override
  {
    FileSystem fileSystem;
    fileSystem.Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    const std::unique_ptr<File> file( fileSystem.Open( "disk", "fonts/consola.ttf" ) );
    ASSERT_TRUE( file );
    font = std::make_shared<Font>( "fonts/consola.ttf", 20 );
    ASSERT_TRUE( font->Load( file.get() ) );
  }

  std::vector<Font::LineData> Lines( const std::string& text, int width, TextFormat wrap = FORMAT_WORDBREAK ) const
  {
    Flags<TextFormat> format = FORMAT_LEFT | FORMAT_TOP | wrap;
    std::vector<Font::LineData> lines;
    font->DetermineLines( text, format, width, lines );
    return lines;
  }

  int WidthOf( const std::string& text ) const { return Lines( text, 100000 ).front().Width(); }

  static std::string TextOf( const Font::LineData& line )
  {
    std::string text;
    for ( const Font::LineData::CharData& c : line.char_data )
    {
      utf8::append( c.code_point, std::back_inserter( text ) );
    }
    return text;
  }
};

TEST_F( TextWrapFixture, BreaksBetweenWordsAndKeepsEveryCharacter )
{
  const auto lines = Lines( PANGRAM, 200 );

  ASSERT_GT( lines.size(), 1u );
  std::string joined;
  for ( const Font::LineData& line : lines )
  {
    ASSERT_FALSE( line.Empty() );
    EXPECT_LE( line.Width(), 200 ) << TextOf( line );
    EXPECT_NE( ' ', TextOf( line ).front() );
    EXPECT_EQ( joined.size(), Value( line.char_data.front().string_index ) );
    joined += TextOf( line );
  }
  EXPECT_EQ( PANGRAM, joined );
}

TEST_F( TextWrapFixture, TrailingSpacesDoNotCountTowardsTheWidth )
{
  const auto lines = Lines( "abc   def", WidthOf( "abc " ) );

  ASSERT_EQ( 2u, lines.size() );
  EXPECT_EQ( "abc   ", TextOf( lines[0] ) );
  EXPECT_EQ( WidthOf( "abc" ), lines[0].Width() );
  EXPECT_EQ( "def", TextOf( lines[1] ) );
  EXPECT_EQ( WidthOf( "def" ), lines[1].Width() );
}

TEST_F( TextWrapFixture, TextThatExactlyFitsIsNotBroken )
{
  EXPECT_EQ( 1u, Lines( "abc def", WidthOf( "abc def" ) ).size() );
  EXPECT_EQ( 2u, Lines( "abc def", WidthOf( "abc def" ) - 1 ).size() );
}

TEST_F( TextWrapFixture, AWordWiderThanTheBoxStaysWhole )
{
  const auto lines = Lines( "a incomprehensibility b", WidthOf( "abcd" ) );

  ASSERT_EQ( 3u, lines.size() );
  EXPECT_EQ( "a ", TextOf( lines[0] ) );
  EXPECT_EQ( "incomprehensibility ", TextOf( lines[1] ) );
  EXPECT_EQ( "b", TextOf( lines[2] ) );
  EXPECT_EQ( 1u, Lines( "   incomprehensibility", WidthOf( "abcd" ) ).size() );
}

TEST_F( TextWrapFixture, NewlinesStillStartLinesOfTheirOwn )
{
  const auto lines = Lines( "abc def\nghi", WidthOf( "abc" ) );

  ASSERT_EQ( 3u, lines.size() );
  EXPECT_EQ( "def", TextOf( lines[1] ) );
  EXPECT_EQ( "ghi", TextOf( lines[2] ) );
  EXPECT_EQ( 8u, Value( lines[2].char_data.front().string_index ) );
}

TEST_F( TextWrapFixture, OnlyWordBreakFormatWraps )
{
  EXPECT_EQ( 1u, Lines( PANGRAM, 200, FORMAT_NONE ).size() );
}

TEST_F( TextWrapFixture, ATextControlWrapsToItsWidth )
{
  const WidgetFactory factory;
  const std::unique_ptr<TextControl> control( factory.CreateTextControl(
    440, 600, 200, 100, PANGRAM, font, CLR_BLUE, FORMAT_TOP | FORMAT_RIGHT | FORMAT_WORDBREAK ) );

  ASSERT_GT( control->GetLineData().size(), 2u );
  for ( const Font::LineData& line : control->GetLineData() )
  {
    EXPECT_LE( line.Width(), 200 );
    EXPECT_EQ( ALIGN_RIGHT, line.justification );
  }
}

TEST_F( TextWrapFixture, OnlyANewlineAtTheEndAddsAnEmptyLine )
{
  EXPECT_EQ( 1u, Lines( "abc", 100000 ).size() );
  EXPECT_EQ( font->Height(), font->TextExtent( "abc" ).y );

  const auto ended = Lines( "abc\n", 100000 );
  ASSERT_EQ( 2u, ended.size() );
  EXPECT_TRUE( ended[1].Empty() );
  EXPECT_EQ( font->Lineskip() + font->Height(), font->TextExtent( "abc\n" ).y );

  const auto gap = Lines( "a\n\nb", 100000 );
  ASSERT_EQ( 3u, gap.size() );
  EXPECT_TRUE( gap[1].Empty() );

  const auto nothing = Lines( "", 100000 );
  ASSERT_EQ( 1u, nothing.size() );
  EXPECT_TRUE( nothing[0].Empty() );
  EXPECT_EQ( 0, font->TextExtent( "" ).y );
}

TEST_F( TextWrapFixture, PositionLookupsCopeWithEmptyLinesAndTheEndOfTheText )
{
  const auto lines = Lines( "ab\n\ncd\n", 100000 );

  EXPECT_EQ( 2u, LinePositionOf( CPSize( 2 ), lines ).first );
  EXPECT_GE( LinePositionOf( CPSize( 4 ), lines ).first, lines.size() );
  EXPECT_EQ( 6u, Value( StringIndexOf( lines.size(), CP0, lines ) ) );
  EXPECT_EQ( 4u, Value( CodePointIndexOf( lines.size(), CP0, lines ) ) );

  const auto nothing = Lines( "", 100000 );
  EXPECT_GE( LinePositionOf( CP0, nothing ).first, nothing.size() );
  EXPECT_EQ( 0u, Value( StringIndexOf( 0, CP0, nothing ) ) );
  EXPECT_EQ( 0u, Value( CodePointIndexOf( 0, CP0, nothing ) ) );
}

TEST_F( TextWrapFixture, TextCanBeInsertedAtTheEndOfATextControl )
{
  const WidgetFactory factory;
  const std::unique_ptr<TextControl> control(
    factory.CreateTextControl( 0, 0, "ab", font, CLR_WHITE, FORMAT_LEFT | FORMAT_TOP ) );
  EXPECT_EQ( font->Height(), control->GetLowerRight().y - control->GetUpperLeft().y );

  control->Insert( control->Length(), "cd" );

  EXPECT_EQ( "abcd", control->GetText() );
}

} // namespace
