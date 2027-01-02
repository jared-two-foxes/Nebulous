#include <Nebulae/Common/FileSystem/DiskFileDevice.h>
#include <Nebulae/Common/FileSystem/FileSystem.h>

#include <Nebulae/Beta/Font/Font.h>
#include <Nebulae/Beta/Gui/Control/ListBox.h>
#include <Nebulae/Beta/Gui/Control/TextControl.h>
#include <Nebulae/Beta/Gui/GuiManager.h>
#include <Nebulae/Beta/Gui/WidgetFactory.h>

#include <Mock/MockRenderSystem.h>
#include <Mock/MockWindow.h>

#include "gtest/gtest.h"

using namespace Nebulae;

class ListBoxRows : public ::testing::Test
{
protected:
  void SetUp() override
  {
    m_fileSystem = std::make_shared<FileSystem>();
    m_fileSystem->Mount( "disk", new DiskFileDevice( "../../tests/Assets" ) );
    m_device = std::make_shared<::testing::NiceMock<MockRenderDevice>>( m_fileSystem, std::make_shared<MockWindow>() );
    m_gui = std::make_unique<GuiManager>( m_fileSystem, m_device );
    m_font = m_gui->GetFont( "fonts/consola.ttf", 24 );
    ASSERT_TRUE( m_font );
    m_list.reset( m_factory.CreateListBox( 100, 100, 300, 130, CLR_WHITE ) );
    m_gui->Register( m_list.get() );
  }

  ListBox::Row* AddRow( const std::string& text )
  {
    auto* row = new ListBox::Row( m_factory, 300, 40, "" );
    row->push_back( text, m_font, CLR_WHITE );
    m_list->Insert( row );
    return row;
  }

  WidgetFactory m_factory;
  std::shared_ptr<FileSystem> m_fileSystem;
  std::shared_ptr<::testing::NiceMock<MockRenderDevice>> m_device;
  std::unique_ptr<GuiManager> m_gui;
  std::shared_ptr<Font> m_font;
  std::unique_ptr<ListBox> m_list;
};

TEST_F( ListBoxRows, PutsEachCellInsideItsRow )
{
  AddRow( "First" );
  const ListBox::Row* row = AddRow( "Second" );
  const Control* cell = row->at( 0 );

  EXPECT_EQ( row, cell->GetParent() );
  EXPECT_GE( cell->GetUpperLeft().x, row->GetUpperLeft().x );
  EXPECT_GE( cell->GetUpperLeft().y, row->GetUpperLeft().y );
  EXPECT_LE( cell->GetLowerRight().x, row->GetLowerRight().x );
  EXPECT_LE( cell->GetLowerRight().y, row->GetLowerRight().y );
}

TEST_F( ListBoxRows, DeletesItsCellsAndReleasesOneThatIsRemoved )
{
  ListBox::Row* row = AddRow( "First" );
  row->push_back( "Second", m_font, CLR_WHITE );
  EXPECT_EQ( 2u, row->GetChildren().size() );

  const std::unique_ptr<Control> removed( row->RemoveCell( 0 ) );
  EXPECT_EQ( nullptr, removed->GetParent() );
  EXPECT_EQ( 1u, row->GetChildren().size() );
}

TEST_F( ListBoxRows, AlignsTextToTheLeftUnlessAskedNotTo )
{
  EXPECT_EQ( static_cast<uint32>( LIST_LEFT | LIST_VCENTER ), m_list->Style() );
  const ListBox::Row* row = AddRow( "Text" );
  EXPECT_EQ( row->GetUpperLeft().x + static_cast<int>( row->Margin() ), row->at( 0 )->GetUpperLeft().x );
}

TEST_F( ListBoxRows, SetsOnlyTheStylesAskedForAndTheDefaults )
{
  m_list->SetStyle( LIST_SINGLESEL | LIST_NOSORT );
  EXPECT_EQ( static_cast<uint32>( LIST_SINGLESEL | LIST_NOSORT | LIST_LEFT | LIST_VCENTER ), m_list->Style() );
}

TEST_F( ListBoxRows, ClickingARowsTextSelectsTheRow )
{
  AddRow( "First" );
  const ListBox::Row* row = AddRow( "Second" );
  const Control* cell = row->at( 0 );
  const Point onText( cell->GetUpperLeft().x + 2, cell->GetUpperLeft().y + 2 );

  m_gui->HandleEvents( GuiManager::TOUCHDOWN, VKC_UNKNOWN, 0, Flags<ModKey>(), onText, Point( 0, 0 ) );
  m_gui->HandleEvents( GuiManager::TOUCHUP, VKC_UNKNOWN, 0, Flags<ModKey>(), onText, Point( 0, 0 ) );

  ASSERT_EQ( 1u, m_list->Selections().size() );
  EXPECT_EQ( row, **m_list->Selections().begin() );
}
