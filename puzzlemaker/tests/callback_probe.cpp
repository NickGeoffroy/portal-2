#include "../editoruicallbacks.h"
#include "action_stubs.h"
#include "../editoritemconnectionantline.h"
#include "../editoruitimeritem.h"
#include "../editoruisubmenu.h"
#include "item_base_probe.h"

// Record commands and undo entries without executing them in the game.
void CQP2EditorViewport::ExecuteKeyAction( KeyAction_t action ) { printf( "key %d\n", action ); }
void CQP2EditorViewport::FilePublish() { puts( "publish" ); }
void CPuzzleMaker::ClientCmd( const char *cmd ) { printf( "command %s\n", cmd ); }
void CEditorUIManager::SetTBeamConnectionType( ConnectionType_t type ) { printf( "beam %d\n", type ); }
void CEditorUIManager::CommitTBeamConnection() { puts( "commit" ); }
CActionFactory *CActionFactory::Get() { static CActionFactory factory; return &factory; }
void CActionFactory::AddAction( IEditorAction *action ) { puts( "add action" ); ::operator delete( action ); }
CToggleUIItem::CToggleUIItem( void (*callback)( CEditorUIPanel * ) )
{
	printf( "coop action %d\n", callback == CoopMenuItemCallback );
}
CSetConnectionVisibility::CSetConnectionVisibility( CEditorItemBase *item, ConnectionVisibility_t mode )
{
	printf( "visibility %u %d\n", item->GetID(), mode );
}
CPlaceConnection::CPlaceConnection( CEditorItemConnection *link, bool add )
{
	printf( "link %u %u %d\n", link->GetSender()->GetID(), link->GetReceiver()->GetID(), add );
}

static CEditorItemBase *selected;
static QString property;
unsigned CEditorItemBase::GetID() const { return m_ID; }
const IntVector3D &CEditorItemBase::GetVoxelPos() const { return m_ivVoxelPos; }
const IntVector3D &CEditorItemBase::GetAngles() const { return m_ivAng; }
CEditorItemBase *CEditorItemFactory::GetSelectedItem() { return selected; }
void CEditorItemFactory::GetItemsOfDataType( const QString &name, QVector<CEditorItemBase *> &out )
{
	printf( "find %s\n", name.Get() );
	out.AddToTail( selected );
}
QString CEditorItemBase::GetPropertyValue( ItemPropertyType_t ) const { return property; }
void CEditorItemBase::SetPropertyValue( ItemPropertyType_t type, const QString &value, bool notify )
{
	printf( "property %u %d %s %d\n", m_ID, type, value.Get(), notify );
	property = value;
}
void CEditorItemFactory::SetItemProperty( CEditorItemBase *item, ItemPropertyType_t type, const QString &value )
{
	item->SetPropertyValue( type, value, false );
}
void CEditorItemFactory::SetSelectedItemProperty( ItemPropertyType_t type, const QString &value )
{
	printf( "selected %d %s\n", type, value.Get() );
	property = value;
}
void CEditorItemBase::EmitSound( ItemSoundEvent_t sound ) { printf( "item sound %d\n", sound ); }
void CEditorItemBase::SetHeartAnimation( AnimationSequence_t anim, bool flag )
{
	printf( "heart %u %d %d\n", m_ID, anim, flag );
}
void CEditorItemBase::QueueHeartAnimation( AnimationSequence_t anim, bool flag )
{
	printf( "queue heart %u %d %d\n", m_ID, anim, flag );
}
const QVector<CEditorItemConnection *> &CEditorItemBase::GetInputs() const { return m_Inputs; }
const QVector<CEditorItemConnection *> &CEditorItemBase::GetOutputs() const { return m_Outputs; }
int CEditorItemBase::GetInputCountForType( ConnectionType_t type ) const
{
	int count = 0;
	for ( int i = 0; i < m_Inputs.Count(); ++i ) if ( m_Inputs[i]->GetType() == type ) ++count;
	return count;
}

// Only the highlight transition is needed here. Routing has its own probe.
CEditorItemConnectionAntLine::CEditorItemConnectionAntLine() = default;
CEditorItemConnectionAntLine::~CEditorItemConnectionAntLine() = default;
void CEditorItemConnectionAntLine::OnUpdate() { abort(); }
bool CEditorItemConnectionAntLine::ShouldFrameUpdate() const { abort(); return false; }
void CEditorItemConnectionAntLine::FrameUpdate() { abort(); }
void CEditorItemConnectionAntLine::Render() { abort(); }
void CEditorItemConnectionAntLine::Export( ExportLimitData_t &, QString * ) { abort(); }
void CEditorItemConnectionAntLine::Highlight( bool on ) { printf( "highlight %d %d\n", GetType(), on ); }

class CallbackItem : public CEditorItemBase
{
	void QueueNextAnimation( AnimationSequence_t anim ) override { printf( "deactivate %d\n", anim ); }
};

void TestCallbacks()
{
	void (*commands[])( CEditorUIPanel * ) = {
		ExitButtonCallback, SelectAllMenuItemCallback, PortalableMenuItemCallback, CarveMenuItemCallback,
		ExtrudeMenuItemCallback, ConnectToMenuItemCallback, DeleteMenuItemCallback, NewChamberMenuItemCallback,
		OpenChamberMenuItemCallback, SaveMenuItemCallback, SaveAsMenuItemCallback, PreviewMenuItemCallback,
		PublishMenuItemCallback, ExportMenuItemCallback, HintMenuItemCallback, KeysMenuItemCallback,
		WikiMenuItemCallback, PuzzlemakerHomeItemCallback, TBeamConnectionMenuItemClickedCallback
	};
	for ( auto callback : commands ) callback( nullptr );
	CallbackItem item;
	item.m_ID = 31;
	CEditorUISubMenu sub( QString( "Options" ) );
	sub.SetItem( &item );
	ItemSubMenuDisabled( &sub );
	auto *row = new CEditorUISubMenuItem( QString( "Toggle" ), &sub );
	sub.AddItem( row );
	auto *choice = new CEditorUISubMenuItem( QString( "Choice" ), &sub );
	sub.AddItem( choice );
	auto *timer = new CEditorUITimerItem( QString( "Timer" ), &sub );
	sub.AddItem( timer );
	sub.SetDefaultCheckedItemIndex( 1 );
	TBeamActivateMenuItemCallback( row );
	TBeamPolarityMenuItemCallback( choice );
	ConnectionVisibilityFlyOutItemMouseEnter( row );
	FlyoutMenuRevertToDefaultIndex( &sub );
	row->SetItemProperty( ITEM_PROPERTY_START_ENABLED );
	TimerMenuItemCallback( timer );
	ItemPropertyToggleCallback( row );
	ConnectionsMenuItemClickedCallback( choice );
	selected = &item;
	CoopMenuItemCallback( row );
	CoopMenuItemCallback( nullptr );
	CoopMenuItemCallback( nullptr );
	ConnectionVisibilityFlyOutItemClicked( choice );
	const char *values[] = { "0", "1", "2", "" };
	for ( auto value : values )
	{
		property = QString( value );
		ItemPropertyToggleCallback( row );
		property = QString( value );
		ItemPropertyToggleFlippedCallback( row );
		property = QString( value );
		DisableOthersMenuItemCallback( row );
		printf( "disabled %d %d %d\n", row->GetGreyedOut(), choice->GetGreyedOut(), timer->GetGreyedOut() );
		property = QString( value );
		choice->SetItemProperty( ITEM_PROPERTY_ANGLED_PANEL_TYPE );
		FlyoutMenuItemCallback( choice );
		choice->SetItemProperty( ITEM_PROPERTY_CUBE_TYPE );
		FlyoutMenuItemCallback( choice );
	}
	timer->SetTime( 17 );
	TimerMenuItemCallback( timer );
	CEditorItemConnectionAntLine links[3];
	CEditorItemBase others[3];
	for ( int pass = 0; pass < 2; ++pass )
	{
		for ( int i = 0; i < 3; ++i )
		{
			others[i].m_ID = 40 + i;
			links[i].SetSender( pass ? &others[i] : &item );
			links[i].SetReceiver( pass ? &item : &others[i] );
			links[i].SetType( i == 0 ? CONNECTION_STANDARD : i == 1 ? CONNECTION_CATAPULT_TARGET : CONNECTION_TBEAM_POLARITY );
			( pass ? item.m_Inputs : item.m_Outputs ).AddToTail( &links[i] );
		}
		ConnectionsMenuVisibleCallback( &sub );
		ConnectionsMenuItemEnterCallback( choice );
		ConnectionsMenuItemLeaveCallback( choice );
		ConnectionsMenuItemClickedCallback( row );
		ConnectionsMenuNotVisibleCallback( &sub );
		item.m_Inputs.RemoveAll();
		item.m_Outputs.RemoveAll();
	}
	selected = nullptr;
}
