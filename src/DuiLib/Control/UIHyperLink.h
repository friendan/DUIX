#ifndef __UIHYPERLINK_H__
#define __UIHYPERLINK_H__

#pragma once

namespace DuiLib
{
	/// 超链接控件：继承 Label，额外提供 href 目标地址与点击打开行为。
	///
	/// XML：`<HyperLink href="https://example.com" text="示例站点" />`
	///
	/// 默认表现（贴近浏览器里的 <a>）：
	///   · 文字带下划线 —— 用 `underline="false"` 或 `text-decoration="none"` 关闭
	///   · 鼠标为手型光标 —— 可用 `cursor` 覆盖
	///   · 点击调系统默认程序打开 href；href 为空时不响应、也不显手型
	///   · 点击同时照常发 DUI_MSGTYPE_CLICK，应用可监听做额外处理
	///
	/// 颜色不自动设定（避免与主题套色互相覆盖）：需要链接蓝时显式写
	/// `color` / `color-hover`，与 Label 的用法完全一致。
	///
	/// 下划线走 CLabelUI 的字体下划线通道（与 Label 完全一致）。D2D 后端曾因
	/// IDWriteTextFormat 没有下划线属性而无法显示，现已在
	/// CD2dRenderContext::DrawText 里改用 IDWriteTextLayout 补齐，
	/// 两种渲染后端表现统一，故本控件不需要再自绘。
	class UILIB_API CHyperLinkUI : public CLabelUI
	{
		DECLARE_DUICONTROL(CHyperLinkUI)
	public:
		CHyperLinkUI();

		LPCTSTR GetClass() const;
		LPVOID GetInterface(LPCTSTR pstrName);

		/// 目标地址（http / https / mailto / 本地文件路径均可，交给 ShellExecute 处理）。
		/// 置空会让控件退化为普通静态文字。
		void SetHref(LPCTSTR pstrHref);
		LPCTSTR GetHref() const;

		/// 下划线开关。对应 XML 的 underline / show-underline / text-decoration。
		void SetUnderline(bool bUnderline);
		bool IsUnderline() const;

		/// 打开当前 href。一般由点击自动触发，也可从代码直接调用。
		/// 失败时静默返回（不弹窗），避免在不适合交互的场景打扰用户。
		void OpenHref();

		void DoEvent(TEventUI& event);
		void SetAttribute(LPCTSTR pstrName, LPCTSTR pstrValue);

	private:
		CDuiString m_sHref;
	};
}

#endif // __UIHYPERLINK_H__
