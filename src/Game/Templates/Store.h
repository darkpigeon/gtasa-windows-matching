#pragma once

#include "../Core/dma.h"

template <typename T, int SIZE>
class CStore
{
public:
    CStore() { m_nextItem = 0; }
    void Init() { m_nextItem = 0; }
    T *GetNextItem() { return &m_storeArray[m_nextItem++]; }
    T &operator[](int32 i) { return m_storeArray[i]; }
    int32 GetItemsUsed() { return m_nextItem; }
    void SetItemsUsed(int32 num) { m_nextItem = num; }
    void ForAllItemsUsed(void (T::*func)());
    T *FirstElement() { return m_storeArray; }
private:
    int32 m_nextItem;
    T m_storeArray[SIZE];
};

// Defined after the class, where libGTASA's DWARF has it (Store.h:68, declared at :50; every other member's body is in
// the class). cl 13 writes a class template's after-class members out after the in-class ones of every instance, and
// so does the original: ModelInfo.cpp's ten ForAllItemsUsed copies (4c6020-4c61d0) follow all ten stores' constructors,
// Init, GetNextItem and SetItemsUsed. It costs +3 symbol numbers in every reader: inside every count-fragile room but
// PedGroup.cpp's, which the declarations Events.h's queues give back pay for (#3750)
template <typename T, int SIZE>
inline void CStore<T, SIZE>::ForAllItemsUsed(void (T::*func)())
{
    for (int32 i = 0; i < m_nextItem; i++)
        (m_storeArray[i].*func)();
}
