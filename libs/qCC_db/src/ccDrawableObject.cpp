//##########################################################################
//#                                                                        #
//#                              CLOUDCOMPARE                              #
//#                                                                        #
//#  This program is free software; you can redistribute it and/or modify  #
//#  it under the terms of the GNU General Public License as published by  #
//#  the Free Software Foundation; version 2 or later of the License.      #
//#                                                                        #
//#  This program is distributed in the hope that it will be useful,       #
//#  but WITHOUT ANY WARRANTY; without even the implied warranty of        #
//#  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the          #
//#  GNU General Public License for more details.                          #
//#                                                                        #
//#          COPYRIGHT: EDF R&D / TELECOM ParisTech (ENST-TSI)             #
//#                                                                        #
//##########################################################################

#include "ccDrawableObject.h"

//Local
#include "ccGenericGLDisplay.h"

ccDrawableObject::ccDrawableObject()
	: m_currentDisplay(nullptr)
{
	setVisible(true);
	setSelected(false);
	lockVisibility(false);
	showColors(false);
	showNormals(false);
	showSF(false);
	enableTempColor(false);
	setTempColor(ccColor::white, false);
	resetGLTransformation();
	showNameIn3D(false);
}

ccDrawableObject::ccDrawableObject(const ccDrawableObject& object)
	: m_visible(object.m_visible)
	, m_selected(object.m_selected)
	, m_lockedVisibility(object.m_lockedVisibility)
	, m_colorsDisplayed(object.m_colorsDisplayed)
	, m_normalsDisplayed(object.m_normalsDisplayed)
	, m_sfDisplayed(object.m_sfDisplayed)
	, m_tempColor(object.m_tempColor)
	, m_colorIsOverridden(object.m_colorIsOverridden)
	, m_glTrans(object.m_glTrans)
	, m_glTransEnabled(object.m_glTransEnabled)
	, m_showNameIn3D(object.m_showNameIn3D)
	, m_nameIn3DPosIsValid(object.m_nameIn3DPosIsValid)
	, m_currentDisplay(object.m_currentDisplay)
{
}

void ccDrawableObject::redrawDisplay()
{
	if (m_currentDisplay)
		m_currentDisplay->redraw();
}

void ccDrawableObject::refreshDisplay(bool only2D/*=false*/)
{
	if (m_currentDisplay)
		m_currentDisplay->refresh(only2D);
}

void ccDrawableObject::prepareDisplayForRefresh()
{
	if (m_currentDisplay)
		m_currentDisplay->toBeRefreshed();
}

/// ccGenericGLDisplay 是 CloudCompare 项目中的一个OpenGL显示接口类，其主要作用是为各种3D显示窗口（如主窗口、子窗口、插件窗口等）提供统一的渲染和交互接口。
void ccDrawableObject::setDisplay(ccGenericGLDisplay* win)
{
	if (win && m_currentDisplay != win)
	{
		/*	win->invalidateViewport();
		通知新窗口其视口（viewport）需要失效，下次重绘时会重新计算视口参数。
			win->aboutToBeRemoved(this);
		通知新窗口，这个对象即将被移除（或切换），窗口可以做一些清理或状态更新。
			win->deprecate3DLayer();
		标记新窗口的3D层（Frame Buffer Object）需要更新，下次重绘时会重新渲染3D内容。*/
		win->invalidateViewport();
		win->aboutToBeRemoved(this);
		win->deprecate3DLayer();
	}

	m_currentDisplay = win;
	if (m_currentDisplay)
	{
		//标记当前窗口的 3D 图层（Layer）为“需要重新渲染”，以便下次刷新时更新其 Frame Buffer Object(FBO)。
		m_currentDisplay->deprecate3DLayer();
	}
}

void ccDrawableObject::removeFromDisplay(const ccGenericGLDisplay* win)
{
	if (m_currentDisplay == win)
	{
		if (m_currentDisplay)
		{
			m_currentDisplay->aboutToBeRemoved(this);
			m_currentDisplay->deprecate3DLayer();
		}
		setDisplay(nullptr);
	}
}

void ccDrawableObject::enableGLTransformation(bool state)
{
	m_glTransEnabled = state;
	if (m_currentDisplay)
	{
		m_currentDisplay->deprecate3DLayer();
	}
}

void ccDrawableObject::setGLTransformation(const ccGLMatrix& trans)
{
	m_glTrans = trans;
	enableGLTransformation(true);
}

void ccDrawableObject::rotateGL(const ccGLMatrix& rotMat)
{
	m_glTrans = rotMat * m_glTrans;
	enableGLTransformation(true);
}

void ccDrawableObject::translateGL(const CCVector3& trans)
{
	m_glTrans += trans;
	enableGLTransformation(true);
}

void ccDrawableObject::resetGLTransformation()
{
	enableGLTransformation(false);
	m_glTrans.toIdentity();
}

void ccDrawableObject::setTempColor(const ccColor::Rgba& col, bool autoActivate/*=true*/)
{
	m_tempColor = col;

	if (autoActivate)
		enableTempColor(true);
}

void ccDrawableObject::setTempColor(const ccColor::Rgb& col, bool autoActivate/*=true*/)
{
	m_tempColor = ccColor::Rgba(col, ccColor::MAX);

	if (autoActivate)
		enableTempColor(true);
}

void ccDrawableObject::getDrawingParameters(glDrawParams& params) const
{
	//color override
	if (isColorOverridden())
	{
		params.showColors = true;
		params.showNorms = hasNormals() && normalsShown()/*false*/;
		params.showSF = false;
	}
	else
	{
		params.showNorms = hasNormals() && normalsShown();
		params.showSF = hasDisplayedScalarField() && sfShown();
		//colors are not displayed if scalar field is displayed
		params.showColors = !params.showSF && hasColors() && colorsShown();
	}
}

bool ccDrawableObject::addClipPlanes(const ccClipPlane& plane)
{
	try
	{
		m_clipPlanes.push_back(plane);
	}
	catch (const std::bad_alloc&)
	{
		//not enough memory
		return false;
	}

	return true;
}

void ccDrawableObject::toggleClipPlanes(CC_DRAW_CONTEXT& context, bool enable)
{
	if (m_clipPlanes.empty())
	{
		return;
	}
	
	//get the set of OpenGL functions (version 2.1)
	QOpenGLFunctions_2_1* glFunc = context.glFunctions<QOpenGLFunctions_2_1>();
	assert(glFunc != nullptr);

	if (glFunc == nullptr)
		return;

	GLint maxPlaneCount = 0;
	glFunc->glGetIntegerv(GL_MAX_CLIP_PLANES, &maxPlaneCount);

	GLint planeCount = static_cast<GLint>(m_clipPlanes.size());
	if (planeCount > maxPlaneCount)
	{
		if (enable)
		{
			ccLog::Warning("[ccDrawableObject::enableClipPlanes] Clipping planes count exceeds the maximum supported number");
		}
		planeCount = maxPlaneCount;
	}
	for (GLint i = 0; i < planeCount; ++i)
	{
		GLenum planeIndex = GL_CLIP_PLANE0 + i;
		if (enable)
		{
			glFunc->glClipPlane(planeIndex, m_clipPlanes[i].equation.u);
			glFunc->glEnable(planeIndex);
		}
		else
		{
			glFunc->glDisable(planeIndex);
		}
	}
}

ccDrawableObject::DisplayState::DisplayState(const ccDrawableObject& dobj)
	: visible(dobj.m_visible)
	, colorsDisplayed(dobj.m_colorsDisplayed)
	, normalsDisplayed(dobj.m_normalsDisplayed)
	, sfDisplayed(dobj.m_sfDisplayed)
	, colorIsOverridden(dobj.m_colorIsOverridden)
	, showNameIn3D(dobj.m_showNameIn3D)
	, display(dobj.m_currentDisplay)
{
}

bool ccDrawableObject::pushDisplayState()
{
	try
	{
		m_displayStateStack.emplace_back(new DisplayState(*this));
	}
	catch (const std::bad_alloc&)
	{
		ccLog::Warning("Not enough memory to push the current display state");
		return false;
	}

	return true;
}

void ccDrawableObject::popDisplayState(bool apply/*=true*/)
{
	if (!m_displayStateStack.empty())
	{
		const DisplayState::Shared state = m_displayStateStack.back();
		if (state && apply)
		{
			applyDisplayState(*state);
		}
		m_displayStateStack.pop_back();
	}
}

void ccDrawableObject::applyDisplayState(const DisplayState& state)
{
	if (state.visible != m_visible)
		setVisible(state.visible);
	if (state.colorsDisplayed != m_colorsDisplayed)
		showColors(state.colorsDisplayed);
	if (state.normalsDisplayed != m_normalsDisplayed)
		showNormals(state.normalsDisplayed);
	if (state.sfDisplayed != m_sfDisplayed)
		showSF(state.sfDisplayed);
	if (state.colorIsOverridden != m_colorIsOverridden)
		enableTempColor(state.colorIsOverridden);
	if (state.showNameIn3D != m_showNameIn3D)
		showNameIn3D(state.showNameIn3D);
	if (state.display != m_currentDisplay)
		setDisplay(state.display);
}


