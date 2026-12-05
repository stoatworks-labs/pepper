#pragma once

#include <FFGLSDK.h>

namespace pepper
{
/**
	Everything of the host's that a call touches, put back as it was: the
	fleet's `HostGLState`, saved on the way into ProcessOpenGL, InitGL and
	DeInitGL of both plugins and restored on every way out.

	Why it is needed here: every `ffglex::Scoped*` helper resets to 0 on exit
	rather than restoring. So each of SW Pepper's frames left the host with no
	program, no vertex array, nothing on texture units 0 and 1 and unit 1
	active, whatever it had bound; the Feed's left no program, no vertex array
	and nothing on unit 0. Loading did the same in small: InitGL's quad left no
	vertex array and no array buffer, and the coat table's scoped binding left
	nothing on the active unit. All measured by `pgtest --glstate`.

	While drawing, blend, depth, scissor and cull are off, there is no unpack
	buffer and the unpack layout is the default: FFGL promises a default state,
	and these would silently blend or clip the frame, or turn the coat table's
	upload (glTexSubImage2D from client memory) into a read at an offset in the
	host's buffer, if a host broke the promise.

	Units 0 to 2 are the ones the plugins bind (Dest, Src and the coat's table);
	the host's active unit is taken and unit 0 made active straight away.

	Declare it BEFORE any Scoped* object, so it is destroyed after them and has
	the last word. `enabled = false` is the --glstate negative control
	(kFaultLeaveBound): the plugin as v0.1.0 shipped it.
*/
class HostGLState
{
public:
	explicit HostGLState( bool enabled = true ) :
		on( enabled )
	{
		if( !on )
			return;
		glGetIntegerv( GL_VIEWPORT, viewport );
		glGetFloatv( GL_COLOR_CLEAR_VALUE, clearColour );
		blend       = glIsEnabled( GL_BLEND );
		depthTest   = glIsEnabled( GL_DEPTH_TEST );
		cullFace    = glIsEnabled( GL_CULL_FACE );
		scissorTest = glIsEnabled( GL_SCISSOR_TEST );
		glGetIntegerv( GL_BLEND_SRC_RGB, &blendSrcRGB );
		glGetIntegerv( GL_BLEND_DST_RGB, &blendDstRGB );
		glGetIntegerv( GL_BLEND_SRC_ALPHA, &blendSrcAlpha );
		glGetIntegerv( GL_BLEND_DST_ALPHA, &blendDstAlpha );
		glGetIntegerv( GL_BLEND_EQUATION_RGB, &blendEqRGB );
		glGetIntegerv( GL_BLEND_EQUATION_ALPHA, &blendEqAlpha );
		glGetIntegerv( GL_CURRENT_PROGRAM, &program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &vertexArray );
		glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &arrayBuffer );
		glGetIntegerv( GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuffer );
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer );
		glGetIntegerv( GL_UNPACK_ALIGNMENT, &unpackAlignment );
		glGetIntegerv( GL_UNPACK_ROW_LENGTH, &unpackRowLength );
		glGetIntegerv( GL_UNPACK_SKIP_ROWS, &unpackSkipRows );
		glGetIntegerv( GL_UNPACK_SKIP_PIXELS, &unpackSkipPixels );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &activeTexture );
		for( int unit = 0; unit < kUnits; ++unit )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &textures[ unit ] );
		}
		glActiveTexture( GL_TEXTURE0 );

		glDisable( GL_BLEND );
		glDisable( GL_DEPTH_TEST );
		glDisable( GL_CULL_FACE );
		glDisable( GL_SCISSOR_TEST );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
		glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
		glPixelStorei( GL_UNPACK_ROW_LENGTH, 0 );
		glPixelStorei( GL_UNPACK_SKIP_ROWS, 0 );
		glPixelStorei( GL_UNPACK_SKIP_PIXELS, 0 );
	}

	~HostGLState()
	{
		if( !on )
			return;
		for( int unit = kUnits - 1; unit >= 0; --unit )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
			glBindTexture( GL_TEXTURE_2D, static_cast< GLuint >( textures[ unit ] ) );
		}
		glActiveTexture( static_cast< GLenum >( activeTexture ) );
		glUseProgram( static_cast< GLuint >( program ) );
		glBindVertexArray( static_cast< GLuint >( vertexArray ) );
		glBindBuffer( GL_ARRAY_BUFFER, static_cast< GLuint >( arrayBuffer ) );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, static_cast< GLuint >( unpackBuffer ) );
		glBindFramebuffer( GL_DRAW_FRAMEBUFFER, static_cast< GLuint >( drawFramebuffer ) );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, static_cast< GLuint >( readFramebuffer ) );
		glPixelStorei( GL_UNPACK_ALIGNMENT, unpackAlignment );
		glPixelStorei( GL_UNPACK_ROW_LENGTH, unpackRowLength );
		glPixelStorei( GL_UNPACK_SKIP_ROWS, unpackSkipRows );
		glPixelStorei( GL_UNPACK_SKIP_PIXELS, unpackSkipPixels );
		glViewport( viewport[ 0 ], viewport[ 1 ], viewport[ 2 ], viewport[ 3 ] );
		glClearColor( clearColour[ 0 ], clearColour[ 1 ], clearColour[ 2 ], clearColour[ 3 ] );
		glBlendFuncSeparate( static_cast< GLenum >( blendSrcRGB ), static_cast< GLenum >( blendDstRGB ), static_cast< GLenum >( blendSrcAlpha ),
		                     static_cast< GLenum >( blendDstAlpha ) );
		glBlendEquationSeparate( static_cast< GLenum >( blendEqRGB ), static_cast< GLenum >( blendEqAlpha ) );
		set( GL_BLEND, blend );
		set( GL_DEPTH_TEST, depthTest );
		set( GL_CULL_FACE, cullFace );
		set( GL_SCISSOR_TEST, scissorTest );
	}

	HostGLState( const HostGLState& )            = delete;
	HostGLState& operator=( const HostGLState& ) = delete;

	static constexpr int kUnits = 3;///< Dest, Src and the coat's table

private:
	static void set( GLenum cap, GLboolean enable )
	{
		if( enable )
			glEnable( cap );
		else
			glDisable( cap );
	}

	bool on;
	GLint viewport[ 4 ]      = {};
	GLfloat clearColour[ 4 ] = {};
	GLboolean blend = GL_FALSE, depthTest = GL_FALSE, cullFace = GL_FALSE, scissorTest = GL_FALSE;
	GLint blendSrcRGB = 0, blendDstRGB = 0, blendSrcAlpha = 0, blendDstAlpha = 0, blendEqRGB = 0, blendEqAlpha = 0;
	GLint program = 0, vertexArray = 0, arrayBuffer = 0, unpackBuffer = 0;
	GLint drawFramebuffer = 0, readFramebuffer = 0;
	GLint unpackAlignment = 4, unpackRowLength = 0, unpackSkipRows = 0, unpackSkipPixels = 0;
	GLint activeTexture      = GL_TEXTURE0;
	GLint textures[ kUnits ] = {};
};

} // namespace pepper
