#pragma once

#include <windows.h>

#include "BSLib/StdextHash.h"
#include <map>
#include <set>
#include <string>
#include <vector>

#include "RefRecords.h"

// Datos de referencia del juego que usan las páginas (archivos de SR_GameRefData\, junto al
// SMC). El original los declara en jmx_commonservers\tools\servicemanager\framework\
// SR_GameRefData.h (las aserciones de la carga citan ese archivo, línea 915).

// Mapa de registros por clave. El constructor borra los registros que tenga y lo vacía
// (0x1000A480 RefObjItem, 0x1000AAF0 RefObjChar, 0x1000AF90 RefSkill, 0x1000B540
// RefSkillMastery, 0x1000BA50 RefQuest, 0x1000BFC0 RefMagicOption, 0x1000C560 RefMagicOptAssign,
// 0x1000CA00 RefLevelExpOffset, 0x1000CDE0 RefSiegeFortress, 0x1000D590 RefServerEventID).
// El destructor borra los registros también (el del binario solo destruye el mapa y los pierde).
template <class T>
class CRefRecordMap : public std::map<DWORD, T*>
{
public:
    CRefRecordMap()
    {
        for (typename std::map<DWORD, T*>::iterator it = this->begin(); it != this->end(); ++it)
            delete it->second;
        this->clear();
    }
    ~CRefRecordMap()
    {
        for (typename std::map<DWORD, T*>::iterator it = this->begin(); it != this->end(); ++it)
            delete it->second;
    }
};

typedef CRefRecordMap<RefObjItem>           RefObjItemMap;
typedef CRefRecordMap<RefObjChar>           RefObjCharMap;
typedef CRefRecordMap<RefSkill>             RefSkillMap;
typedef CRefRecordMap<RefSkillMastery>      RefSkillMasteryMap;
typedef CRefRecordMap<RefQuest>             RefQuestMap;
typedef CRefRecordMap<RefMagicOption>       RefMagicOptionMap;
typedef CRefRecordMap<RefMagicOptAssign>    RefMagicOptAssignMap;
typedef CRefRecordMap<RefLevelExpOffset>    RefLevelExpOffsetMap;
typedef CRefRecordMap<RefSiegeFortress>     RefSiegeFortressMap;
typedef CRefRecordMap<RefServerEventID>     RefServerEventIDMap;

// Raza (RefMagicOptAssign::Race) -> identificadores de las opciones mágicas (0x1003BB60).
typedef std::map<BYTE, std::set<WORD> >     RefMagicOptionSetMap;

// Clave de texto (columna 1 de los Text*.txt) -> texto (columna 8).
typedef stdext::hash_map<std::string, std::string> RefTextHashMap;

// Almacén de los datos de referencia (172 bytes; constructor 0x1000A330/0x1000A380, destructor
// 0x10003610/0x100036C0). Hay uno solo, creado y cargado la primera vez que se pide
// (GetInstance) y destruido por CMainWindow::Destroy (DestroyInstance).
class CGameRefData
{
public:
    // 0x1000A270: el almacén. La primera vez lo crea y lo carga; si la carga falla, registra
    // "failed to initialize reference data !!!", lo destruye y devuelve NULL (la llamada
    // siguiente vuelve a intentarlo).
    static CGameRefData* GetInstance();

    // En línea en CMainWindow::Destroy (0x100015C0): vacía los textos y destruye el almacén.
    static void DestroyInstance()
    {
        if (s_pInstance)
        {
            ReleaseTextData();
            delete s_pInstance;
            s_pInstance = NULL;
        }
    }

    // 0x1003BA60: vacía la tabla de textos del almacén (s_pInstance->m_hashText.clear()).
    static void ReleaseTextData();

    // Búsquedas de las páginas. Devuelven el registro de la clave o NULL si no está.

    // 0x10014E70 (almacén en eax, clave en la pila): objeto de ItemData.txt por ID.
    RefObjItem* GetRefObjItem(DWORD dwID);
    // 0x1001AE40 (almacén en ecx, clave en eax): habilidad de SkillData.txt por ID.
    RefSkill* GetRefSkill(DWORD dwID);
    // 0x10010430 (almacén en ecx, clave en eax): fila de LevelData.txt por nivel.
    RefLevelExpOffset* GetRefLevelExpOffset(DWORD dwLevel);
    // 0x100293C0 (almacén en ecx, clave en eax): opción mágica de MagicOption.txt por ID. Las
    // páginas que la llevan en línea llaman a m_mapMagicOption.find (0x10029460).
    RefMagicOption* GetRefMagicOption(DWORD dwID);
    // 0x1003BFA0 (clave en edx, almacén en esi): texto de la clave (TextDataName.txt,
    // TextUISystem.txt, TextQuest.txt); "" si no está.
    const char* GetText(const char* pszKey);
    // 0x1003BEB0 (vector en eax, almacén en esi): vacía vecItem y le añade, en el orden de los
    // ID, cada objeto con Service != 0 cuyo "es de pago" (CashItem && !Bionic && TypeID1 == 3,
    // como 1 o 0) sea igual a bCashItem y cuyos TypeID2 y TypeID3 sean wTypeID2 y wTypeID3.
    void GetItemList(std::vector<RefObjItem*>& vecItem, BOOL bCashItem, WORD wTypeID2,
                     WORD wTypeID3);
    // 0x1003BAB0 (almacén en eax): copia en setOption los identificadores de opción mágica de la
    // raza (ver BuildMagicOptionSets); false, sin tocar setOption, si la raza no tiene entrada.
    bool GetMagicOptionSet(BYTE byRace, std::set<WORD>& setOption);

    RefObjItemMap           m_mapItem;              // +0    ItemData.txt (lista)
    RefObjCharMap           m_mapChar;              // +12   CharacterData.txt (lista)
    RefSkillMap             m_mapSkill;             // +24   SkillData.txt (lista)
    RefSkillMasteryMap      m_mapSkillMastery;      // +36   SkillMasteryData.txt
    RefQuestMap             m_mapQuest;             // +48   QuestData.txt
    RefMagicOptionMap       m_mapMagicOption;       // +60   MagicOption.txt
    RefMagicOptAssignMap    m_mapMagicOptAssign;    // +72   MagicOptionAssign.txt
    RefLevelExpOffsetMap    m_mapLevelExpOffset;    // +84   LevelData.txt
    RefSiegeFortressMap     m_mapSiegeFortress;     // +96   SiegeFortress.txt
    RefMagicOptionSetMap    m_mapMagicOptionSet;    // +108  BuildMagicOptionSets
    RefServerEventIDMap     m_mapServerEventID;     // +120  RefServerEventID.txt
    RefTextHashMap          m_hashText;             // +132  Text*.txt

private:
    // 0x1003B3A0: carga todos los archivos en s_pInstance; false si alguno falló (los demás se
    // cargan igual).
    static bool LoadAll();
    // 0x1003B800 (archivo en edi): añade a m_hashText la columna 8 de cada fila con la clave de la
    // columna 1.
    bool LoadTextData(const char* pszFile);
    // 0x1003B630 (archivo en ecx): variante con CRefDataParser que lee nColumnCount columnas por
    // fila (máximo 10) y añade la novena con la clave de la primera. El original no la llama.
    bool LoadTextDataColumns(const char* pszFile, int nColumnCount);
    // 0x1003BB60: llena m_mapMagicOptionSet a partir de MagicOptionAssign.txt y MagicOption.txt.
    void BuildMagicOptionSets();

    static CGameRefData* s_pInstance;       // 0x100D6BBC
};

C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapChar) == 12);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapSkill) == 24);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapSkillMastery) == 36);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapQuest) == 48);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapMagicOption) == 60);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapMagicOptAssign) == 72);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapLevelExpOffset) == 84);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapSiegeFortress) == 96);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapMagicOptionSet) == 108);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_mapServerEventID) == 120);
C_ASSERT(FIELD_OFFSET(CGameRefData, m_hashText) == 132);
C_ASSERT(sizeof(CGameRefData) == 0xAC);
