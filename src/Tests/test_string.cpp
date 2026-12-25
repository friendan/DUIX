// CDuiString：自引用赋值 / 追加、缓冲区长度、ANSI 转换、格式化
#include "TestHarness.h"

// H04：堆上的长串 TrimLeft 成短串
DUI_TEST(str_trimleft)
{
	CDuiString s = Repeat(_T(' '), 100) + _T("abc");
	s.TrimLeft();
	CHECK(s == _T("abc"));
	CDuiString t = Repeat(_T(' '), 10) + Repeat(_T('x'), 90);
	t.TrimLeft();
	CHECK(t == Repeat(_T('x'), 90));
}

// H05：堆上的长串被截短后再追加
DUI_TEST(str_append_shrink)
{
	CDuiString s = Repeat(_T('a'), 100);
	s.SetAt(5, 0);
	s += _T("x");
	CHECK(s == _T("aaaaax"));
}

// H05：s += s、用自身缓冲区内的指针赋值
DUI_TEST(str_self)
{
	CDuiString s = Repeat(_T('q'), 80);
	s += s;
	CHECK(s.GetLength() == 160 && s == Repeat(_T('q'), 160));
	CDuiString t = _T("short");
	t += t;
	CHECK(t == _T("shortshort"));
	CDuiString u = Repeat(_T('r'), 100);
	u = u.GetData() + 10;
	CHECK(u == Repeat(_T('r'), 90));
	u = u.GetData() + 60;
	CHECK(u == Repeat(_T('r'), 30));
}

// H03：LPCSTR 赋值 / 追加
DUI_TEST(str_ansi)
{
	std::string a(200, 'z');
	CDuiString s; s = a.c_str();
	CHECK(s == Repeat(_T('z'), 200));
	s += a.c_str();
	CHECK(s.GetLength() == 400);
	s = "";
	CHECK(s.IsEmpty());
}

// H06：SmallFormat 超长截断到 63 字符
DUI_TEST(str_smallformat)
{
	CDuiString s; s.SmallFormat(_T("%s"), Repeat(_T('w'), 200).GetData());
	CHECK(s.GetLength() == 63);
	s.SmallFormat(_T("%d,%d"), 12, 34);
	CHECK(s == _T("12,34"));
}

// H07：Format 长串与短串
DUI_TEST(str_format)
{
	CDuiString s; int n = s.Format(_T("%s-%d"), Repeat(_T('f'), 1000).GetData(), 7);
	CHECK(n == 1002 && s.GetLength() == 1002 && s.Right(2) == _T("-7"));
	s.Format(_T("%d"), 5);
	CHECK(s == _T("5"));
}

// L07：同一个 CMarkup 再次 LoadFromMem 要换成新文档
DUI_TEST(markup_reload_mem)
{
	CMarkup m;
	char a[] = "<Alpha x=\"1\"/>";
	char b[] = "<Beta y=\"2\"/>";
	SETUP(m.LoadFromMem((BYTE*)a, (DWORD)strlen(a)));
	SETUP(_tcscmp(m.GetRoot().GetName(), _T("Alpha")) == 0);
	CHECK(m.LoadFromMem((BYTE*)b, (DWORD)strlen(b)));
	CHECK(_tcscmp(m.GetRoot().GetName(), _T("Beta")) == 0);
}
