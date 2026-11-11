// --- Library Settings > Categories ---------------------------------------------------
// (platform/categories.h) The presets and the user's own, each ticked to be in
// the library's LB/RB cycle. X edits a ticked category's titles, Y makes one.

class CategoryTitlesScreen : public ListScreen
{
public:
    explicit CategoryTitlesScreen(const std::string& id) : m_id(id), m_typing(false), m_deleted(false)
    {
        memset(&m_ov, 0, sizeof(m_ov));
        memset(m_text, 0, sizeof(m_text));
    }
    // (also Library Settings > Hidden Titles: the kHidden list, ticked = hidden)
    bool IsHiddenList() const { return m_id == categories::kHidden; }
    const wchar_t* Header()
    {
        categories::Category c;
        m_header = IsHiddenList()                   ? std::wstring(L"Hidden Titles")
                   : categories::Find(m_id, c) ? c.name
                                               : std::wstring(L"Category");
        return m_header.c_str();
    }
    const wchar_t* CurrentHeading() { return IsHiddenList() ? L"Hidden" : L"Titles"; }
    std::wstring Current()
    {
        if (m_deleted)
            return L"Deleted";
        unsigned on = 0;
        for (size_t i = 0; i < m_in.size(); i++)
            on += m_in[i];
        wchar_t b[48];
        if (IsHiddenList())
            _snwprintf_s(b, 48, _TRUNCATE, on == 1 ? L"%u title hidden" : L"%u titles hidden", on);
        else
            _snwprintf_s(b, 48, _TRUNCATE, on == 1 ? L"%u title ticked" : L"%u titles ticked", on);
        return b;
    }
    // Every title the library found, whichever library it's in.
    void Rebuild()
    {
        const std::vector<library::Game>& games = AllGames();
        std::vector<std::string> members = categories::Members(m_id);
        m_order.clear();
        for (size_t i = 0; i < games.size(); i++)
            m_order.push_back(i);
        std::sort(m_order.begin(), m_order.end(), ByGameName(games));
        items.clear();
        m_in.clear();
        for (size_t i = 0; i < m_order.size(); i++)
        {
            const library::Game& g = games[m_order[i]];
            items.push_back(g.name);
            m_in.push_back(!m_deleted && categories::Matches(m_id, g, members) ? 1 : 0);
        }
    }
    bool Tickboxes() { return true; }
    int Ticked(int i) { return i < 0 || i >= (int)m_in.size() ? -1 : m_in[i]; }
    std::wstring About(int i)
    {
        if (m_deleted)
            return L"This category was deleted.";
        if (i < 0 || i >= (int)m_order.size())
            return L"No titles found yet. The library searches your drives when it first opens.";
        const library::Game& g = AllGames()[m_order[i]];
        return Widen(g.path) + (IsHiddenList() ? L"\r\n\r\nTicked titles are kept out of the library. A ticks "
                                                 L"or unticks it."
                                               : L"\r\n\r\nA ticks or unticks it.");
    }
    void Press(HXUIOBJ, int i)
    {
        if (m_deleted || i < 0 || i >= (int)m_order.size())
            return;
        const library::Game& g = AllGames()[m_order[i]];
        categories::SetMember(m_id, g, !m_in[i]);
        g_generation++;
    }
    const wchar_t* YLabel()
    {
        categories::Category c;
        return !m_deleted && categories::Find(m_id, c) && c.custom ? L"Rename" : NULL;
    }
    void Y(HXUIOBJ scene, int)
    {
        categories::Category c;
        if (m_typing || m_deleted || !categories::Find(m_id, c) || !c.custom)
            return;
        memset(&m_ov, 0, sizeof(m_ov));
        wcsncpy_s(m_text, c.name.c_str(), _TRUNCATE);
        int user = SignedInUser();
        DWORD r = ShowKeyboard(user < 0 ? 0 : user, VKBD_DEFAULT, c.name.c_str(), L"Rename Category",
                               L"The name the library shows for this category.", m_text, 40, &m_ov);
        m_typing = r == ERROR_IO_PENDING || r == ERROR_SUCCESS;
        if (!m_typing)
            SetStatus(scene, L"Cannot Open Keyboard");
    }
    const wchar_t* XLabel()
    {
        categories::Category c;
        return !m_deleted && categories::Find(m_id, c) && c.custom ? L"Delete" : NULL;
    }
    void X(HXUIOBJ scene, int)
    {
        categories::Category c;
        if (m_deleted || !categories::Find(m_id, c) || !c.custom)
            return;
        if (!m_confirm.Ask(0))
        {
            SetStatus(scene, L"Press X again to delete " + c.name + L".");
            return;
        }
        categories::Delete(m_id);
        Log("categories: %s deleted", m_id.c_str());
        m_deleted = true;
        g_generation++;
        SetStatus(scene, c.name + L" deleted.");
    }
    void Tick(HXUIOBJ scene)
    {
        if (!m_typing || !XHasOverlappedIoCompleted(&m_ov))
            return;
        m_typing = false;
        if (XGetOverlappedExtendedError(&m_ov) != ERROR_SUCCESS || !m_text[0])
            return;
        categories::Rename(m_id, m_text);
        g_generation++;
        SetStatus(scene, L"Renamed.");
    }

private:
    struct ByGameName
    {
        const std::vector<library::Game>* games;
        explicit ByGameName(const std::vector<library::Game>& g) : games(&g) {}
        bool operator()(size_t a, size_t b) const
        {
            return _wcsicmp((*games)[a].name.c_str(), (*games)[b].name.c_str()) < 0;
        }
    };
    std::string m_id;
    std::wstring m_header;
    std::vector<size_t> m_order;        // AllGames() indices, by name
    std::vector<int> m_in;
    bool m_typing, m_deleted;
    XOVERLAPPED m_ov;
    wchar_t m_text[64];
    Confirm m_confirm;
};

class CategoriesScreen : public ListScreen
{
public:
    CategoriesScreen() : m_typing(false)
    {
        memset(&m_ov, 0, sizeof(m_ov));
        memset(m_text, 0, sizeof(m_text));
    }
    const wchar_t* Header() { return L"Categories"; }
    const wchar_t* CurrentHeading() { return L"In the Library"; }
    std::wstring Current()
    {
        unsigned on = 0;
        for (size_t i = 0; i < m_all.size(); i++)
            on += m_all[i].shown;
        wchar_t b[48];
        _snwprintf_s(b, 48, _TRUNCATE, L"%u of %u shown", on, (unsigned)m_all.size());
        return b;
    }
    void Rebuild()
    {
        m_all = categories::All();
        items.clear();
        for (size_t i = 0; i < m_all.size(); i++)
            items.push_back(m_all[i].name);
    }
    bool Tickboxes() { return true; }
    int Ticked(int i) { return i < 0 || i >= (int)m_all.size() ? -1 : m_all[i].shown ? 1 : 0; }
    std::wstring About(int i)
    {
        if (i < 0 || i >= (int)m_all.size())
            return L"";
        const categories::Category& c = m_all[i];
        std::wstring what;
        if (c.id == "xbla")
            what = L"Every Xbox Live Arcade game found.";
        else if (c.id == "original")
            what = L"Every Original Xbox game found.";
        else if (c.id == "emulators")
            what = L"Everything in the Emulators folders.";
        else
            what = L"The titles you tick for it. X chooses them.";
        return what + L"\r\n\r\nTicked categories are in the library: LB and RB switch between them. "
                      L"Y makes a new one.";
    }
    void Press(HXUIOBJ, int i)
    {
        if (i < 0 || i >= (int)m_all.size())
            return;
        categories::SetShown(m_all[i].id, !m_all[i].shown);
        g_generation++;
    }
    const wchar_t* XLabel() { return L"Edit Titles"; }
    void X(HXUIOBJ scene, int i)
    {
        if (i < 0 || i >= (int)m_all.size())
            return;
        if (m_all[i].automatic)
        {
            SetStatus(scene, L"Cannot Edit. Filled Automatically");
            return;
        }
        OpenListScreen(scene, new CategoryTitlesScreen(m_all[i].id));
    }
    const wchar_t* YLabel() { return L"New Category"; }
    void Y(HXUIOBJ scene, int)
    {
        if (m_typing)
            return;
        memset(&m_ov, 0, sizeof(m_ov));
        memset(m_text, 0, sizeof(m_text));
        int user = SignedInUser();
        DWORD r = ShowKeyboard(user < 0 ? 0 : user, VKBD_DEFAULT, L"", L"New Category",
                               L"A name for the category, e.g. Racing Games.", m_text, 40, &m_ov);
        m_typing = r == ERROR_IO_PENDING || r == ERROR_SUCCESS;
        if (!m_typing)
            SetStatus(scene, L"Cannot Open Keyboard");
    }
    void Tick(HXUIOBJ scene)
    {
        if (!m_typing || !XHasOverlappedIoCompleted(&m_ov))
            return;
        m_typing = false;
        if (XGetOverlappedExtendedError(&m_ov) != ERROR_SUCCESS || !m_text[0])
            return;
        std::string id = categories::Create(m_text);
        Log("categories: %s made", id.c_str());
        g_generation++;
        if (!id.empty())
            OpenListScreen(scene, new CategoryTitlesScreen(id));   // straight to ticking its titles
    }

private:
    std::vector<categories::Category> m_all;
    bool m_typing;
    XOVERLAPPED m_ov;
    wchar_t m_text[64];
};

HRESULT OpenCategories(HXUIOBJ from)
{
    return OpenListScreen(from, new CategoriesScreen());
}

HRESULT OpenHiddenTitles(HXUIOBJ from)
{
    return OpenListScreen(from, new CategoryTitlesScreen(categories::kHidden));
}
