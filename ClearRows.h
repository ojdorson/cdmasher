#ifndef CLEAR_ROWS_H
#define CLEAR_ROWS_H

#include <ColumnListView.h>


// BColumnListView::Clear() deletes the rows but leaves its focus row pointing at one of them,
// and the next arrow key calls into freed memory. RemoveRow() moves the focus off a row it removes.
inline void
ClearRows(BColumnListView* list)
{
	while (BRow* row = list->RowAt(0)) {
		list->RemoveRow(row);
		delete row;
	}
}

#endif
