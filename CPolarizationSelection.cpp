// CPolarizationSelection.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CPolarizationSelection.h"


// CPolarizationSelection dialog

IMPLEMENT_DYNAMIC(CPolarizationSelection, CDialogEx)

CPolarizationSelection::CPolarizationSelection(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_SETPANGLES, pParent)
{

}

CPolarizationSelection::~CPolarizationSelection()
{
}

void CPolarizationSelection::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Control(pDX, IDC_LIST3, m_candi_list);
    DDX_Control(pDX, IDC_LIST1, m_select_list);
}


BEGIN_MESSAGE_MAP(CPolarizationSelection, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON1, &CPolarizationSelection::OnBnClickedButton1)
    ON_BN_CLICKED(IDC_BUTTON2, &CPolarizationSelection::OnBnClickedButton2)
    ON_BN_CLICKED(IDC_BUTTON3, &CPolarizationSelection::OnBnClickedButton3)
    ON_BN_CLICKED(IDC_BUTTON4, &CPolarizationSelection::OnBnClickedButton4)
    ON_BN_CLICKED(IDC_BUTTON5, &CPolarizationSelection::OnBnClickedButton5)
    ON_BN_CLICKED(IDOK, &CPolarizationSelection::OnBnClickedOk)
END_MESSAGE_MAP()


// CPolarizationSelection message handlers
static CString GetExeDir()
{
    TCHAR path[MAX_PATH] = { 0 };
    GetModuleFileName(nullptr, path, MAX_PATH);

    PathRemoveFileSpec(path);
    return CString(path);
}
void CPolarizationSelection::Initialize(bool enable_co) {
	int i;
	CString str;
	for (i = 0; i < 72; i++) {
		str.Format(L"%d", 5 * i);
		m_candi_list.InsertString(i, str);
	}
    m_state = enable_co;
    str = m_state ? L"co-polarization" : L"cross-polarization";
    SetDlgItemText(IDC_STATIC_POL_CONFIG, str);
    CString name = m_state ? L"\\co_pol.txt" : L"\\cross_pol.txt";
    CString filePath = GetExeDir() + name;
    CFileException ex;
    CStdioFile file;

    if (file.Open(filePath,
        CFile::modeRead |
        CFile::typeText,
        &ex))
    {
        // 先清空原内容
        m_select_list.ResetContent();

        CString line;

        // 逐行读取
        while (file.ReadString(line))
        {
            m_select_list.AddString(line);
        }

        file.Close();
    }
    for (int i = m_candi_list.GetCount() - 1; i >= 0; i--)
    {
        CString candiText;
        m_candi_list.GetText(i, candiText);

        bool found = false;

        // 在 select_list 中查找
        for (int j = 0; j < m_select_list.GetCount(); j++)
        {
            CString selectText;
            m_select_list.GetText(j, selectText);

            if (candiText == selectText)
            {
                found = true;
                break;
            }
        }

        // 没找到 → 删除
        if (found)
        {
            m_candi_list.DeleteString(i);
        }
    }
}
void CPolarizationSelection::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
    int count =
        m_candi_list.GetSelCount();

    if (count > 0)
    {
        CArray<int, int> selItems;

        selItems.SetSize(count);

        m_candi_list.GetSelItems(
            count,
            selItems.GetData());

        for (int i = 0; i < count; i++)
        {
            CString text;
            m_candi_list.GetText(
                selItems[i],
                text);
            
            m_select_list.AddString(text);
        }
        for (int i = count - 1; i >= 0; i--)
        {
            m_candi_list.DeleteString(selItems[i]);
        }
        
    }
}

void CPolarizationSelection::OnBnClickedButton2()
{
    // TODO: Add your control notification handler code here
    int count =
        m_select_list.GetSelCount();

    if (count > 0)
    {
        CArray<int, int> selItems;

        selItems.SetSize(count);

        m_select_list.GetSelItems(
            count,
            selItems.GetData());

        for (int i = 0; i < count; i++)
        {
            CString text;
            m_select_list.GetText(
                selItems[i],
                text);
            
            m_candi_list.AddString(text);
        }
        for (int i = count - 1; i >= 0; i--)
        {
            m_select_list.DeleteString(selItems[i]);
        }
        
    }
}

void CPolarizationSelection::OnBnClickedButton3()
{
    // TODO: Add your control notification handler code here
    int i;
    CString str;
    for (i = 0; i < 72; i++) {
        str.Format(L"%d", 5 * i);
        m_candi_list.InsertString(i, str);
    }
    m_select_list.ResetContent();
}

void CPolarizationSelection::OnBnClickedButton4()
{
    // TODO: Add your control notification handler code here
    m_select_list.ResetContent();
    m_candi_list.ResetContent();
    Initialize(m_state);
}

void CPolarizationSelection::OnBnClickedButton5()
{
    // TODO: Add your control notification handler code here
    m_select_list.ResetContent();
    m_candi_list.ResetContent();
    m_state = !m_state;
    Initialize(m_state);
}

void CPolarizationSelection::OnBnClickedOk()
{
    // TODO: Add your control notification handler code here
    CString name = m_state ? L"\\co_pol.txt" : L"\\cross_pol.txt";
    CString filePath = GetExeDir() + name;

    CStdioFile file;
    CFileException ex;

    if (file.Open(filePath, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &ex))
    {
        // 按行写入每个变量
        int count = m_select_list.GetCount();

        for (int i = 0; i < count; i++)
        {
            CString text;

            m_select_list.GetText(i, text);

            file.WriteString(text + _T("\n"));
        }

        file.Close();
    }
    else
    {
        TCHAR szErr[1024];
        ex.GetErrorMessage(szErr, 1024);
        AfxMessageBox(_T("Failed to save measInfo.txt: ") + CString(szErr));
    }

    CDialogEx::OnOK();
}
