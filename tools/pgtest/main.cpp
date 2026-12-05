/**
    pgtest -- render SW Pepper and SW Pepper Feed offline, and measure what
    the glass is doing.

    The mixer gets TWO inputs: `inputTextures[0]` is Dest, the layer below --
    the stage seen through the sheet (`--input-a`); `[1]` is Src, this layer
    -- the hidden screen (`--input-b`). They may be different sizes, with
    different hardware padding, rendered to a third.

        pgtest --out /tmp/f.png      a picture, through the real plugin (--plugin feed for the feed)
        pgtest --list                every parameter, for the sweep (--plugin feed for the feed's)
        pgtest --names               no name over 16 bytes or duplicated; index 0 is Linear Light
        pgtest --mixer               two inputs, two MaxUVs, and the guards
        pgtest --additive            the ghost only ever adds light, in linear light
        pgtest --energy              a clear film: R + T = 1, per pixel, every sheet
        pgtest --fresnel             Brewster's null and Abeles' identity, out of the picture
        pgtest --double              a thick pane's images: their weights and where they land
        pgtest --coating             a coated sheet: Al or TiO2, interfering, from both sides
        pgtest --falloff             the screen's luminance falls off its normal as cos^p
        pgtest --polarised           polarised light through the pyramid, against a 3D trace
        pgtest --geometry            dots land where the mirror puts them; the keystone
        pgtest --ripple              the foil rings at its frame's mode frequencies, by FFT
        pgtest --opacity             Opacity is the source's light; at 0 the glass stays
        pgtest --pyramid             the near face shows the clip the right way round
        pgtest --feed                SW Pepper Feed's arms are reflections, exactly where stated
        pgtest --mutation            one character of the shipped GLSL fails --double
        pgtest --alpha               premultiplied in and out: a keyed input is that input over black
        pgtest --handover            the clock as Resolume sends it: the hand-over's step, repeat draws
        pgtest --glstate             the host's GL state as found, after InitGL, draws and DeInitGL
        pgtest --construct           the first constructors are quick and touch no disk (run alone)
        pgtest --bench               ms/frame at 720p, 1080p and 4K, pane and pyramid
        pgtest --pipe                raw frames in, raw frames out (two inputs)

    PGTEST_RENDERER=software renders on Apple's software renderer instead of
    the GPU.

    Every check renders through the REAL plugin class in a headless CGL
    context and measures the property out of the picture against the
    harness's own model (Harness.h), at 640x360 and at 320x180, and carries
    a negative control that builds the wrong answer into the real plugin
    (`SetFaultForTest`) and shows the check rejects it. Every tolerance is
    derived from something stated -- float roundoff through a counted number
    of operations, the subsample grid, a texel -- and AGENTS.md lists them.
*/

#include "Harness.h"

namespace
{

//---------------------------------------------------------------------------
// --list, --names
//---------------------------------------------------------------------------
template< typename P >
int listOf( P& plugin, unsigned count, unsigned aboutFirst )
{
	std::printf( "%-4s %-22s %-9s %10s   %-16s %s\n", "id", "name", "kind", "value", "range", "elements" );
	for( unsigned int id = 0; id < count; ++id )
	{
		const char* name = plugin.GetParamName( id );
		if( id >= aboutFirst )
		{
			std::printf( "%-4u %-22s %-9s %10s   %-16s %s\n", id, name ? name : "", "about", "-", "-", "the Stoatworks About block; not swept" );
			continue;
		}
		const char* kind = "standard";
		switch( plugin.GetParamType( id ) )
		{
		case FF_TYPE_BOOLEAN: kind = "boolean"; break;
		case FF_TYPE_EVENT: kind = "event"; break;
		case FF_TYPE_INTEGER: kind = "integer"; break;
		case FF_TYPE_OPTION: kind = "option"; break;
		case FF_TYPE_RED: kind = "red"; break;
		case FF_TYPE_GREEN: kind = "green"; break;
		case FF_TYPE_BLUE: kind = "blue"; break;
		case FF_TYPE_TEXT: kind = "text"; break;
		default: break;
		}
		RangeStruct range = plugin.GetParamRange( id );
		std::string elements;
		//An option's range reads back 0..1 whatever its element count.
		if( plugin.GetParamType( id ) == FF_TYPE_OPTION )
		{
			const unsigned n = std::max( 1u, plugin.GetNumParamElements( id ) );
			range.min        = 0.0f;
			range.max        = static_cast< float >( n ) - 1.0f;
			for( unsigned e = 0; e < n; ++e )
				elements += std::string( e ? " | " : "" ) + plugin.GetParamElementName( id, e );
		}
		char rangeText[ 32 ] = {};
		std::snprintf( rangeText, sizeof( rangeText ), "[%g .. %g]", range.min, range.max );
		std::printf( "%-4u %-22s %-9s %10.4f   %-16s %s\n", id, name ? name : "", kind, plugin.GetFloatParameter( id ), rangeText, elements.c_str() );
	}
	return 0;
}

int runList( bool feed )
{
	if( feed )
	{
		Feed plugin;
		return listOf( plugin, Feed::PT_COUNT, Feed::PT_ABOUT_FIRST );
	}
	Pepper plugin;
	return listOf( plugin, Pepper::PT_COUNT, Pepper::PT_ABOUT_FIRST );
}

template< typename P >
int namesOf( P& plugin, unsigned count, const char* label )
{
	int over = 0;
	std::vector< std::string > seen;
	for( unsigned int id = 0; id < count; ++id )
	{
		const char* name = plugin.GetParamName( id );
		if( name == nullptr )
			continue;
		if( std::strlen( name ) > 16 )
		{
			std::printf( "  %s %-3u  %-28s %zu bytes\n", label, id, name, std::strlen( name ) );
			++over;
		}
		if( std::find( seen.begin(), seen.end(), std::string( name ) ) != seen.end() )
		{
			std::printf( "  %s %-3u  %-28s duplicate\n", label, id, name );
			++over;
		}
		seen.push_back( name );
	}
	return over;
}

int runNames()
{
	std::printf( "names: sixteen bytes at most, none twice, and the mixer's two load-bearing ones\n\n" );
	Pepper mixer;
	Feed feed;
	const int overMixer = namesOf( mixer, Pepper::PT_COUNT, "SW Pepper" );
	const int overFeed  = namesOf( feed, Feed::PT_COUNT, "SW Pepper Feed" );
	Check( overMixer == 0, fmt( "SW Pepper: %.0f parameter names over 16 bytes or duplicated, of %.0f", overMixer, Pepper::PT_COUNT ) );
	Check( overFeed == 0, fmt( "SW Pepper Feed: %.0f parameter names over 16 bytes or duplicated, of %.0f", overFeed, Feed::PT_COUNT ) );

	const std::string ids[ 2 ]   = { names::kMixerId, names::kFeedId };
	const std::string shown[ 2 ] = { names::kMixerName, names::kFeedName };
	Check( ids[ 0 ].size() == 4 && ids[ 1 ].size() == 4 && ids[ 0 ] != ids[ 1 ], "the two plugin IDs are four bytes and different (" + ids[ 0 ] + ", " + ids[ 1 ] + ")" );
	Check( shown[ 0 ].size() <= 16 && shown[ 1 ].size() <= 16,
	       fmt( "the display names fit Resolume's sixteen bytes (%.0f and %.0f)", shown[ 0 ].size(), shown[ 1 ].size() ) );

	//Index 0 is sacrificial: Arena does not expose a mixer's first parameter
	//(genlock, wipe, relay, lenticular), so its default must be right for ever.
	const char* first = mixer.GetParamName( 0 );
	Check( first != nullptr && std::strcmp( first, "Linear Light" ) == 0 && mixer.GetParamType( 0 ) == FF_TYPE_BOOLEAN && mixer.GetFloatParameter( 0 ) == 1.0f,
	       std::string( "parameter 0, which Arena hides, is " ) + ( first ? first : "(none)" ) + " (boolean, default on)" );
	const char* opacity = mixer.GetParamName( Pepper::PT_OPACITY );
	Check( opacity != nullptr && std::strcmp( opacity, "Opacity" ) == 0 && mixer.GetParamType( Pepper::PT_OPACITY ) == FF_TYPE_STANDARD
	           && mixer.GetFloatParameter( Pepper::PT_OPACITY ) == 1.0f,
	       "the source's light is a standard parameter named Opacity (Arena binds it to the layer fader), default 1" );

	//The feed and the simulator's pyramid read the same two controls the
	//same way: same names, same defaults, same elements.
	bool same = std::strcmp( mixer.GetParamName( Pepper::PT_SIDES ), feed.GetParamName( Feed::PT_SIDES ) ) == 0
	            && std::strcmp( mixer.GetParamName( Pepper::PT_CENTRE ), feed.GetParamName( Feed::PT_CENTRE ) ) == 0
	            && mixer.GetFloatParameter( Pepper::PT_SIDES ) == feed.GetFloatParameter( Feed::PT_SIDES )
	            && mixer.GetFloatParameter( Pepper::PT_CENTRE ) == feed.GetFloatParameter( Feed::PT_CENTRE )
	            && mixer.GetNumParamElements( Pepper::PT_SIDES ) == feed.GetNumParamElements( Feed::PT_SIDES );
	for( unsigned e = 0; same && e < mixer.GetNumParamElements( Pepper::PT_SIDES ); ++e )
		same = std::strcmp( mixer.GetParamElementName( Pepper::PT_SIDES, e ), feed.GetParamElementName( Feed::PT_SIDES, e ) ) == 0;
	Check( same, "Sides and Centre are the same controls, defaults and elements in both plugins" );
	//Both plugins convert through the same two functions in Controls.cpp;
	//--feed shows the two layouts agree in the picture.
	Check( SidesFromParam( 0.0f ) == 4 && SidesFromParam( 1.0f ) == 3 && std::fabs( CentreFromParam( ParamForCentre( kCentreDefault ) ) - kCentreDefault ) < 1e-6,
	       "Sides element 0 is four, 1 is three; Centre's mapping inverts to its default" );
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --mixer: two inputs, two sizes, two MaxUVs; the stage through the glass
// and the screen in it each land where they should; nothing of the padding
// reaches the picture. The negative control folds Dest's MaxUV into the
// vertex shader: the genlock trap.
//---------------------------------------------------------------------------
void mixerCheck( int outW, int outH, int fault )
{
	const InputSpec dest = InputSpec::Padded( 200, 120, 256, 256 );
	const InputSpec src  = InputSpec::Padded( 96, 70, 128, 128 );
	const QuadCard destCard = quadCard( dest.usedW, dest.usedH, false );
	const QuadCard srcCard  = quadCard( src.usedW, src.usedH, true );

	MixRig rig;
	if( !rig.Init( outW, outH, dest, src, true, fault ) )
	{
		Check( false, "the rig initialises" );
		return;
	}
	physics( rig );
	const World w = worldFor( asked( rig.plugin ), outW, outH, static_cast< double >( src.usedW ) / src.usedH );
	if( !quiet )
		std::printf( "  out %dx%d; Dest %dx%d of %dx%d; Src %dx%d of %dx%d\n", outW, outH, dest.usedW, dest.usedH, dest.hwW, dest.hwH, src.usedW,
		             src.usedH, src.hwW, src.hwH );

	auto renderWith = [ & ]( const Image& d, const Image& s ) {
		rig.UploadDest( d );
		rig.UploadSrc( s );
		rig.Render();
		return rig.PixelsF();
	};
	const ImageF tMap   = renderWith( flatField( dest.usedW, dest.usedH, kWhite ), flatField( src.usedW, src.usedH, kBlack ) );
	const ImageF stage  = renderWith( destCard.image, flatField( src.usedW, src.usedH, kBlack ) );
	const ImageF rMap   = renderWith( flatField( dest.usedW, dest.usedH, kBlack ), flatField( src.usedW, src.usedH, kWhite ) );
	const ImageF ghost  = renderWith( flatField( dest.usedW, dest.usedH, kBlack ), srcCard.image );

	//Each picture divided by its own white: what the plugin SAMPLED, per
	//pixel, free of the glass's own Fresnel weights.
	auto ratio = [ & ]( const ImageF& img, const ImageF& white, int x, int y, double out[ 3 ] ) {
		const double m = channel( white, outW, x, y, 0 );
		for( int c = 0; c < 3; ++c )
			out[ c ] = m > 1e-3 ? channel( img, outW, x, y, c ) / channel( white, outW, x, y, c ) : -1.0;
		return m > 1e-3;
	};

	for( int side = 0; side < 2; ++side )
	{
		const bool isDest       = side == 0;
		const QuadCard& card    = isDest ? destCard : srcCard;
		const ImageF& img       = isDest ? stage : ghost;
		const ImageF& white     = isDest ? tMap : rMap;
		const char* label       = isDest ? "Dest, seen through the glass" : "Src, in the glass";
		int sentinel = 0, checked = 0;
		double worst = 0.0;
		double sx = 0, sy = 0, mass = 0;
		const int markerHalf = l1( card.marker, card.quadrant[ 0 ] ) / 2;
		for( int y = 0; y < outH; ++y )
			for( int x = 0; x < outW; ++x )
			{
				double r[ 3 ];
				if( !ratio( img, white, x, y, r ) )
					continue;
				const Rgb seen = { toByte( r[ 0 ] ), toByte( r[ 1 ] ), toByte( r[ 2 ] ) };
				if( l1( seen, kSentinel ) < kSentinelNear )
					++sentinel;
				//The marker's colour, nearer it than any quadrant's: Src's
				//marker is closer to its own quadrant 1 than to quadrant 0.
				int nearestQuadrant = 1 << 20;
				for( const Rgb& q : card.quadrant )
					nearestQuadrant = std::min( nearestQuadrant, l1( seen, q ) );
				if( l1( seen, card.marker ) < std::min( markerHalf, nearestQuadrant ) )
				{
					sx += x + 0.5;
					sy += y + 0.5;
					mass += 1.0;
				}
				//Which quadrant every subsample of this pixel sampled, if one.
				int quadrant = -1;
				bool clean   = true;
				for( const auto& q : kSub )
				{
					double u, v;
					if( isDest )
					{
						//Dest is sampled once, at the pixel's centre.
						u = ( x + 0.5 ) / outW;
						v = ( y + 0.5 ) / outH;
					}
					else
					{
						const PaneHit h = paneRay( w, rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] ) );
						if( !h.onScreen )
						{
							clean = false;
							break;
						}
						u = h.u;
						v = h.v;
					}
					const int usedW = isDest ? dest.usedW : src.usedW, usedH = isDest ? dest.usedH : src.usedH;
					const double ux = u * usedW, vy = v * usedH;//in texels
					//Two texels clear of every boundary: the quadrant edges and the marker.
					const bool nearEdge = std::fabs( ux - usedW / 2 ) < 2.0 || std::fabs( vy - usedH / 2 ) < 2.0 || ux < 2.0 || vy < 2.0
					                      || ux > usedW - 2.0 || vy > usedH - 2.0
					                      || ( ux > card.x0 - 2.0 && ux < card.x1 + 2.0 && vy > card.y0 - 2.0 && vy < card.y1 + 2.0 );
					const int qd = ( vy >= usedH / 2 ? 2 : 0 ) + ( ux >= usedW / 2 ? 1 : 0 );
					if( nearEdge || ( quadrant >= 0 && qd != quadrant ) )
					{
						clean = false;
						break;
					}
					quadrant = qd;
				}
				if( !clean || quadrant < 0 )
					continue;
				++checked;
				const Rgb want = card.quadrant[ quadrant ];
				worst          = std::max( { worst, std::fabs( r[ 0 ] - want.r / 255.0 ), std::fabs( r[ 1 ] - want.g / 255.0 ), std::fabs( r[ 2 ] - want.b / 255.0 ) } );
			}
		Check( sentinel == 0, std::string( "  " ) + label + fmt( ": no texture padding reached the picture (%.0f sentinel pixels)", sentinel ) );
		Check( checked > 200 && worst <= kLightTol,
		       std::string( "  " ) + label + fmt( ": each quadrant is its own flat colour (%.0f pixels, worst %.2g, tolerance %.0e)", checked, worst, kLightTol ) );

		//The marker: Dest's at its own place in the frame; Src's where the
		//pane's mirror puts the floor point.
		double wantX, wantY, tolX, tolY;
		if( isDest )
		{
			wantX = card.markerU * outW;
			wantY = card.markerV * outH;
			//One Dest texel of output, the sampling's own blur.
			tolX = static_cast< double >( outW ) / dest.usedW;
			tolY = static_cast< double >( outH ) / dest.usedH;
		}
		else
		{
			project( w, mirror( w.sheets[ 0 ], paneScreenPoint( w, card.markerU, card.markerV ) ), wantX, wantY );
			double ax, ay;
			project( w, mirror( w.sheets[ 0 ], paneScreenPoint( w, card.markerU + 1.0 / src.usedW, card.markerV + 1.0 / src.usedH ) ), ax, ay );
			tolX = std::fabs( ax - wantX ) + 0.375;
			tolY = std::fabs( ay - wantY ) + 0.375;
		}
		const double gotX = mass > 0 ? sx / mass : -1, gotY = mass > 0 ? sy / mass : -1;
		Check( mass > 0 && std::fabs( gotX - wantX ) <= tolX && std::fabs( gotY - wantY ) <= tolY,
		       std::string( "  " ) + label + fmt( ": the marker is at (%.2f, %.2f) px", gotX, gotY )
		           + fmt( ", predicted (%.2f, %.2f), tolerance (%.2f, %.2f)", wantX, wantY, tolX, tolY ) );
	}
}

int runMixer()
{
	std::printf( "a mixer takes two inputs, of two sizes, with two MaxUVs\n\n" );
	{
		MixRig rig;
		if( !rig.Init( 320, 200 ) )
			return 1;
		rig.UploadDest( videoCard( 320, 200 ) );
		rig.UploadSrc( figureCard( 320, 200 ) );
		Check( rig.RenderBroken( 2, -2 ) == FF_FAIL, "a null input ARRAY returns FF_FAIL" );
		Check( rig.RenderBroken( 0, -1 ) == FF_FAIL, "zero input textures returns FF_FAIL" );
		Check( rig.RenderBroken( 1, -1 ) == FF_FAIL, "one input texture returns FF_FAIL" );
		Check( rig.RenderBroken( 2, 0 ) == FF_FAIL, "a null Dest returns FF_FAIL" );
		Check( rig.RenderBroken( 2, 1 ) == FF_FAIL, "a null Src returns FF_FAIL" );
		Check( rig.RenderBroken( 2, -1, true ) == FF_FAIL, "a zero-sized Dest returns FF_FAIL" );
		Check( rig.Render(), "and two real inputs still render afterwards" );
	}
	{
		FeedRig rig;
		if( !rig.Init( 320, 180, InputSpec::Exact( 320, 180 ) ) )
			return 1;
		rig.process.numInputTextures = 0;
		Check( rig.plugin.ProcessOpenGL( &rig.process ) == FF_FAIL, "SW Pepper Feed: no input returns FF_FAIL" );
		rig.process.numInputTextures = 1;
		rig.inputs[ 0 ]              = nullptr;
		Check( rig.plugin.ProcessOpenGL( &rig.process ) == FF_FAIL, "SW Pepper Feed: a null input returns FF_FAIL" );
		rig.inputs[ 0 ] = &rig.inStruct;
		Check( rig.Render(), "SW Pepper Feed: and a real input still renders" );
	}
	//A host's GL state as the plugin found it: no texture left on any of
	//the three units it uses (the coat's table is the third), unit 0 active.
	auto unitsClean = [ & ]( int fault ) {
		MixRig rig;
		if( !rig.Init( 320, 180, false, fault ) )
			return;
		rig.Set( "Coating", static_cast< float >( CoatingKind::Aluminium ) );
		rig.UploadDest( videoCard( 320, 180 ) );
		rig.UploadSrc( figureCard( 320, 180 ) );
		rig.Render();
		GLint active = 0, bound[ 3 ] = { -1, -1, -1 };
		glGetIntegerv( GL_ACTIVE_TEXTURE, &active );
		for( int u = 0; u < 3; ++u )
		{
			glActiveTexture( GL_TEXTURE0 + u );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &bound[ u ] );
		}
		glActiveTexture( GL_TEXTURE0 );
		Check( active == GL_TEXTURE0 && bound[ 0 ] == 0 && bound[ 1 ] == 0 && bound[ 2 ] == 0,
		       fmt( "after a coated frame, texture units 0, 1 and 2 are empty (%.0f, %.0f, ", bound[ 0 ], bound[ 1 ] ) + fmt( "%.0f) and unit 0 is active (unit %.0f)", bound[ 2 ], active - GL_TEXTURE0 ) );
	};
	std::printf( "\n" );
	unitsClean( kFaultNone );
	const int leaked = failuresOf( [ & ] { unitsClean( kFaultLeaveBound ); } );
	Negative( leaked > 0, fmt( "the coat's table left bound on unit 2 fails %.0f assertion(s)", leaked ) );
	const int outs[ 2 ][ 2 ] = { { 320, 200 }, { 320, 180 } };
	for( const auto& o : outs )
	{
		std::printf( "\n" );
		mixerCheck( o[ 0 ], o[ 1 ], kFaultNone );
		const int caught = failuresOf( [ & ] { mixerCheck( o[ 0 ], o[ 1 ], kFaultFoldedMaxUV ); } );
		Negative( caught > 0, fmt( "Dest's MaxUV folded into the vertex shader fails %.0f assertion(s)", caught ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// The pane's predicted transmittance of the stage at one pixel, for one
// channel's index: the mean of its four subsamples, each the clear film's
// unpolarised T at its own incidence, or 1 where the subsample does not meet
// the pane.
//---------------------------------------------------------------------------
double predictedT( const World& w, double eta, int x, int y )
{
	double sum = 0.0;
	for( const auto& q : kSub )
	{
		const Vec3 d = rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] );
		const PaneHit h = paneRay( w, d );
		if( !h.sheet )
		{
			sum += 1.0;
			continue;
		}
		const Fresnel f = fresnelAt( h.cosi, eta );
		sum += 0.5 * ( filmT( f.Rs ) + filmT( f.Rp ) );
	}
	return 0.25 * sum;
}

//---------------------------------------------------------------------------
// --additive
//---------------------------------------------------------------------------
void additiveCheck( int W, int H, int fault, bool gammaNegative )
{
	//1. The ghost of black adds nothing, to the bit, in the shipped settings.
	if( !gammaNegative )
	{
		Image blackSrc, halfSrc;
		for( int pass = 0; pass < 2; ++pass )
		{
			MixRig rig;
			if( !rig.Init( W, H, false, fault ) )
				return;
			rig.Set( "Ripple", 0.0f );
			rig.UploadDest( videoCard( W, H ) );
			Image src = graphicCard( W, H );
			for( int y = 0; y < H; ++y )
				for( int x = 0; x < W; ++x )
					if( pass == 0 || x < W / 2 )
						put( src, W, x, y, kBlack );
			rig.UploadSrc( src );
			rig.Render();
			( pass ? halfSrc : blackSrc ) = rig.Pixels();
		}
		//The ghost of Src's column u = 1/2 stands at the frame's centre
		//column (the camera is square on), and the pane does not move x.
		int differ = 0, differRight = 0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
				for( int c = 0; c < 4; ++c )
				{
					const size_t at = ( static_cast< size_t >( y ) * W + x ) * 4 + c;
					if( blackSrc[ at ] != halfSrc[ at ] )
						( x < W / 2 - 1 ? differ : differRight )++;
				}
		Check( differ == 0, fmt( "  a black Src adds exactly nothing: the left half, over its black, is the black-Src picture to the bit (%.0f bytes differ)", differ ) );
		Check( differRight > 0, fmt( "  (and the right half, over the picture, is not: %.0f bytes differ)", differRight ) );
	}

	//2. Nothing is darker than the stage dimmed by the glass, for any Src;
	//with a black Src it IS that, to the float.
	{
		MixRig rig;
		if( !rig.Init( W, H, true, fault ) )
			return;
		physics( rig );
		rig.Set( "Source Level", ParamForSourceStops( kSourceStopsDefault ) );
		const Image stage = videoCard( W, H );
		rig.UploadDest( stage );
		const Image held = premultiplied( stage );//what the plugin is handed
		const Asked a = asked( rig.plugin );
		const World w = worldFor( a, W, H, static_cast< double >( W ) / H );
		double worstBlack = 0.0, worstDarker = 0.0;
		for( int pass = 0; pass < 2; ++pass )
		{
			rig.UploadSrc( pass == 0 ? flatField( W, H, kBlack ) : graphicCard( W, H ) );
			rig.Render();
			const ImageF out = rig.PixelsF();
			for( int y = 0; y < H; ++y )
				for( int x = 0; x < W; ++x )
				{
					const size_t at = ( static_cast< size_t >( y ) * W + x ) * 4;
					for( int c = 0; c < 3; ++c )
					{
						//Linear Light off: the stage's light is its signal, premultiplied
						//in and out (the picture over black).
						const double want = predictedT( w, a.eta[ c ], x, y ) * held[ at + c ] / 255.0;
						const double got  = out[ at + c ];
						if( pass == 0 )
							worstBlack = std::max( worstBlack, std::fabs( got - want ) );
						else
							worstDarker = std::max( worstDarker, want - got );
					}
				}
		}
		Check( worstBlack <= kLightTol, fmt( "  under a black Src the stage is dimmed by exactly the film's T at each pixel's incidence (worst %.2g, tolerance %.0e)", worstBlack, kLightTol ) );
		Check( worstDarker <= kLightTol, fmt( "  under any Src no pixel is darker than that dimmed stage (worst %.2g below, tolerance %.0e)", worstDarker, kLightTol ) );
	}

	//3. Superposition, in linear light: the picture of stage and screen is
	//the picture of the stage plus the picture of the screen.
	{
		MixRig rig;
		if( !rig.Init( W, H, true, fault ) )
			return;
		rig.Set( "Ripple", 0.0f );
		rig.Set( "Linear Light", gammaNegative ? 0.0f : 1.0f );
		rig.Set( "Source Level", ParamForSourceStops( 0.0 ) );
		rig.Set( "Stage Level", ParamForStageStops( -1.0 ) );
		ImageF pics[ 3 ];
		const Image destOf[ 3 ] = { videoCard( W, H ), videoCard( W, H ), flatField( W, H, kBlack ) };
		const Image srcOf[ 3 ]  = { graphicCard( W, H ), flatField( W, H, kBlack ), graphicCard( W, H ) };
		for( int k = 0; k < 3; ++k )
		{
			rig.UploadDest( destOf[ k ] );
			rig.UploadSrc( srcOf[ k ] );
			rig.Render();
			pics[ k ] = rig.PixelsF();
		}
		double worst = 0.0;
		long n       = 0;
		for( size_t i = 0; i < pics[ 0 ].size(); i += 4 )
			for( int c = 0; c < 3; ++c )
			{
				double L[ 3 ];
				for( int k = 0; k < 3; ++k )
					L[ k ] = decodeSrgb( pics[ k ][ i + c ] );//premultiplied: the picture over black
				if( L[ 0 ] >= 0.999 )
					continue;
				worst = std::max( worst, std::fabs( L[ 0 ] - L[ 1 ] - L[ 2 ] ) );
				++n;
			}
		Check( n > 1000 && worst <= kLightTol,
		       fmt( "  L(stage, screen) = L(stage, black) + L(black, screen) in linear light, %.0f samples (worst %.2g, tolerance %.0e)", n, worst, kLightTol ) );

		//Superposition holds under ANY decode the encode inverts, so it
		//cannot see a wrong one. The stage alone pins it: its light is
		//T x Stage Level x the card's own light, by IEC 61966-2-1. (The
		//gamma-space negative control fails this too.)
		{
			const Asked a = asked( rig.plugin );
			const World w = worldFor( a, W, H, static_cast< double >( W ) / H );
			const Image stage  = premultiplied( destOf[ 1 ] );
			double worstStage  = 0.0;
			for( int y = 0; y < H; ++y )
				for( int x = 0; x < W; ++x )
				{
					const size_t at = ( static_cast< size_t >( y ) * W + x ) * 4;
					for( int c = 0; c < 3; ++c )
					{
						const double want = predictedT( w, a.eta[ c ], x, y ) * a.stageGain * decodeSrgb( stage[ at + c ] / 255.0 );
						const double got  = decodeSrgb( pics[ 1 ][ at + c ] );
						worstStage        = std::max( worstStage, std::fabs( got - want ) );
					}
				}
			Check( worstStage <= kLightTol, fmt( "  and L(stage, black) is T x Stage Level x the card's sRGB-decoded light (worst %.2g, tolerance %.0e)", worstStage, kLightTol ) );
		}
	}
}

int runAdditive()
{
	std::printf( "the ghost only ever adds light: black disappears, nothing is darker than the dimmed stage\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		additiveCheck( r[ 0 ], r[ 1 ], kFaultNone, false );
		const int over  = failuresOf( [ & ] { additiveCheck( r[ 0 ], r[ 1 ], kFaultAlphaOver, false ); } );
		const int gamma = failuresOf( [ & ] { additiveCheck( r[ 0 ], r[ 1 ], kFaultNone, true ); } );
		Negative( over > 0, fmt( "the ghost laid OVER the stage (a dark source darkens it) fails %.0f assertion(s)", over ) );
		Negative( gamma > 0, fmt( "the add done in gamma space fails %.0f assertion(s)", gamma ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --energy
//---------------------------------------------------------------------------
void energyCheck( int W, int H, int fault, bool tinted, int onlySheet = -1 )
{
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	physics( rig );
	const double tint[ 3 ] = { 0.9, 0.7, 0.5 };
	if( tinted )
	{
		rig.Set( "Tint", static_cast< float >( tint[ 0 ] ) );
		rig.Set( "Tint_Green", static_cast< float >( tint[ 1 ] ) );
		rig.Set( "Tint_Blue", static_cast< float >( tint[ 2 ] ) );
	}
	for( int k = 0; k < static_cast< int >( SheetKind::Count ); ++k )
	{
		if( onlySheet >= 0 && k != onlySheet )
			continue;
		if( tinted && k != static_cast< int >( SheetKind::FloatGlass ) )
			continue;
		rig.Set( "Sheet", static_cast< float >( k ) );
		const Asked a = asked( rig.plugin );
		const World w = worldFor( a, W, H, static_cast< double >( W ) / H );

		rig.UploadDest( flatField( W, H, kBlack ) );
		rig.UploadSrc( flatField( W, H, kWhite ) );
		rig.Render();
		const ImageF R = rig.PixelsF();
		rig.UploadDest( flatField( W, H, kWhite ) );
		rig.UploadSrc( flatField( W, H, kBlack ) );
		rig.Render();
		const ImageF T = rig.PixelsF();

		double worst = 0.0, leastLoss = 1.0;
		long n       = 0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
			{
				if( !pixelOnScreen( w, x, y, 0.002 ) )
					continue;
				++n;
				double want[ 3 ] = { 1.0, 1.0, 1.0 };
				if( tinted )
				{
					for( int c = 0; c < 3; ++c )
					{
						double sum = 0.0;
						for( const auto& q : kSub )
						{
							const PaneHit h = paneRay( w, rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] ) );
							const Fresnel f = fresnelAt( h.cosi, a.eta[ c ] );
							const double tp = std::pow( a.tint[ c ], 1.0 / f.cosT );
							sum += 0.5 * ( filmR( f.Rs, tp ) + filmT( f.Rs, tp ) + filmR( f.Rp, tp ) + filmT( f.Rp, tp ) );
						}
						want[ c ] = 0.25 * sum;
					}
				}
				for( int c = 0; c < 3; ++c )
				{
					const double got = channel( R, W, x, y, c ) + channel( T, W, x, y, c );
					worst            = std::max( worst, std::fabs( got - want[ c ] ) );
					leastLoss        = std::min( leastLoss, 1.0 - got );
				}
			}
		const char* sheet = NameOf( static_cast< SheetKind >( k ) );
		if( tinted )
			Check( n > 1000 && worst <= kLightTol && leastLoss > 0.01,
			       std::string( "  " ) + sheet + fmt( ", tint (%.1f, %.1f, %.1f): R + T falls short of 1 by the absorption", tint[ 0 ], tint[ 1 ], tint[ 2 ] )
			           + fmt( " (%.0f pixels, worst %.2g off the prediction, least loss %.3f)", n, worst, leastLoss ) );
		else
			Check( n > 1000 && worst <= kLightTol,
			       std::string( "  " ) + sheet + fmt( " (n %.4f to %.4f, red to blue): R + T = 1 at every pixel", a.eta[ 0 ], a.eta[ 2 ] ) + fmt( " (%.0f pixels, worst %.2g, tolerance %.0e)", n, worst, kLightTol ) );
	}
}

int runEnergy()
{
	std::printf( "a clear film reflects what it does not transmit: R + T = 1, per pixel, per sheet\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		energyCheck( r[ 0 ], r[ 1 ], kFaultNone, false );
		energyCheck( r[ 0 ], r[ 1 ], kFaultNone, true );
		const int caught = failuresOf( [ & ] { energyCheck( r[ 0 ], r[ 1 ], kFaultOneSurface, false, 0 ); } );
		Negative( caught > 0, fmt( "transmission through one surface only, 1 - R, fails %.0f assertion(s)", caught ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// The film's reflectance of a POLARISED source at one pixel, as the shader
// meets it: each subsample's s and p film weights, the source's field
// projected onto that path's s direction.
//---------------------------------------------------------------------------
double predictedPolarisedR( const World& w, double eta, Vec3 E, int x, int y, bool& allOnScreen )
{
	double sum  = 0.0;
	allOnScreen = true;
	for( const auto& q : kSub )
	{
		const Vec3 d    = rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] );
		const PaneHit h = paneRay( w, d );
		if( !h.onScreen )
		{
			allOnScreen = false;
			continue;
		}
		const Fresnel f = fresnelAt( h.cosi, eta );
		Vec3 n          = w.sheets[ 0 ].normal;
		if( rig::dot( d, n ) > 0.0 )
			n = n * -1.0;
		const Vec3 s    = rig::normalize( rig::cross( d, n ) );
		const Vec3 rd   = h.reflected;
		const Vec3 e    = E - rd * rig::dot( E, rd );
		const double fs = rig::dot( e, s ) * rig::dot( e, s ) / rig::dot( e, e );
		sum += fs * filmR( f.Rs ) + ( 1.0 - fs ) * filmR( f.Rp );
	}
	return 0.25 * sum;
}

//---------------------------------------------------------------------------
// --fresnel
//---------------------------------------------------------------------------
struct BrewsterResult
{
	double n[ 3 ] = {}, nullRow[ 3 ] = {}, predictedRow[ 3 ] = {}, ratio[ 3 ] = { 1, 1, 1 }, ratioBound[ 3 ] = {};
	bool found[ 3 ] = {};
};

/// Renders the centre column with the source polarised p (Vertical) and s
/// (Horizontal) at the sheet angle that puts green's Brewster angle on the
/// level ray, and finds each channel's p null: each channel's index is its
/// own, so red's null sits above green's and blue's below.
BrewsterResult brewster( int W, int H, int fault, int sheet )
{
	BrewsterResult r;
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return r;
	physics( rig );
	rig.Set( "Sheet", static_cast< float >( sheet ) );
	const double green = ChannelIndex( static_cast< SheetKind >( sheet ), kRayChannel );
	rig.Set( "Sheet Angle", ParamForSheetAngle( 0.5 * kPi - std::atan( green ) ) );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( flatField( W, H, kWhite ) );
	const Asked a = asked( rig.plugin );
	const World w = worldFor( a, W, H, static_cast< double >( W ) / H );

	std::vector< double > p[ 3 ], s[ 3 ];
	for( int c = 0; c < 3; ++c )
	{
		p[ c ].resize( H );
		s[ c ].resize( H );
	}
	for( int pass = 0; pass < 2; ++pass )
	{
		rig.Set( "Polarisation", pass == 0 ? 2.0f : 1.0f );
		rig.Render();
		const ImageF img = rig.PixelsF();
		for( int c = 0; c < 3; ++c )
			for( int y = 0; y < H; ++y )
				( pass == 0 ? p : s )[ c ][ y ] = 0.5 * ( channel( img, W, W / 2 - 1, y, c ) + channel( img, W, W / 2, y, c ) );
	}
	std::vector< bool > valid( H, false );
	for( int y = 0; y < H; ++y )
		valid[ y ] = pixelOnScreen( w, W / 2 - 1, y, 0.002 ) && pixelOnScreen( w, W / 2, y, 0.002 );
	for( int c = 0; c < 3; ++c )
	{
		const std::vector< double >& pc = p[ c ];
		const double n                  = a.eta[ c ];
		r.n[ c ]                        = n;
		int best                        = -1;
		for( int y = 1; y + 1 < H; ++y )
			if( valid[ y - 1 ] && valid[ y ] && valid[ y + 1 ] && ( best < 0 || pc[ y ] < pc[ best ] ) )
				best = y;
		if( best < 0 )
			continue;
		r.found[ c ]     = true;
		const double den = pc[ best - 1 ] - 2.0 * pc[ best ] + pc[ best + 1 ];
		r.nullRow[ c ]   = best + 0.5 + ( den > 0.0 ? 0.5 * ( pc[ best - 1 ] - pc[ best + 1 ] ) / den : 0.0 );
		r.ratio[ c ]     = pc[ best ] / s[ c ][ best ];

		//Where the level camera ray meets the sheet at incidence 90 - phi, a
		//ray tilted up by alpha meets it at 90 - phi - alpha: the null is at
		//alpha = 90 - phi - atan(n).
		const double alpha  = 0.5 * kPi - a.angle - std::atan( n );
		r.predictedRow[ c ] = ( std::tan( alpha ) / w.tanY + 1.0 ) * 0.5 * H;

		//The bound on the null's depth: the harness's own model of that pixel,
		//its subsamples up to 7/8 px off the null and its columns off centre.
		bool on = false;
		const double modelP = 0.5 * ( predictedPolarisedR( w, n, { 0, 0, 1 }, W / 2 - 1, best, on ) + predictedPolarisedR( w, n, { 0, 0, 1 }, W / 2, best, on ) );
		const double modelS = 0.5 * ( predictedPolarisedR( w, n, { 1, 0, 0 }, W / 2 - 1, best, on ) + predictedPolarisedR( w, n, { 1, 0, 0 }, W / 2, best, on ) );
		r.ratioBound[ c ]   = modelP / modelS;
	}
	return r;
}

struct AbelesResult
{
	double residual = 0.0, modelResidual = 0.0, floatBound = 0.0, Rs = 0.0, Rp = 0.0;///< the worst channel; R of green
};

/// At incidence 45 degrees exactly, the reflectances of one surface obey
/// R_p = R_s^2 (Abeles, 1950) whatever the index. Read off the film: its
/// R_f = 2R/(1+R) inverts to R = R_f/(2 - R_f). Each channel, at its own
/// index.
AbelesResult abeles( int W, int H, int fault, int sheet )
{
	AbelesResult r;
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return r;
	physics( rig );
	rig.Set( "Sheet", static_cast< float >( sheet ) );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( flatField( W, H, kWhite ) );

	//The sheet angle that puts the centre ray of pixel (W/2, H/2) at 45
	//degrees' incidence, by bisection on the harness's own world.
	const int px = W / 2, py = H / 2;
	double lo = 40.0 * kDegree, hi = 50.0 * kDegree;
	for( int it = 0; it < 60; ++it )
	{
		const double mid = 0.5 * ( lo + hi );
		rig.Set( "Sheet Angle", ParamForSheetAngle( mid ) );
		Asked a = asked( rig.plugin );
		a.angle = mid;
		const World w   = worldFor( a, W, H, static_cast< double >( W ) / H );
		const PaneHit h = paneRay( w, rayAt( w, px + 0.5, py + 0.5 ) );
		//A steeper sheet meets the level ray more nearly face on.
		( std::acos( h.cosi ) > 45.0 * kDegree ? lo : hi ) = mid;
	}
	rig.Set( "Sheet Angle", ParamForSheetAngle( 0.5 * ( lo + hi ) ) );
	const Asked a = asked( rig.plugin );
	const World w = worldFor( a, W, H, static_cast< double >( W ) / H );

	double film[ 2 ][ 3 ];
	for( int pass = 0; pass < 2; ++pass )
	{
		rig.Set( "Polarisation", pass == 0 ? 1.0f : 2.0f );
		rig.Render();
		const ImageF img = rig.PixelsF();
		for( int c = 0; c < 3; ++c )
			film[ pass ][ c ] = channel( img, W, px, py, c );
	}
	for( int c = 0; c < 3; ++c )
	{
		const double Rs = film[ 0 ][ c ] / ( 2.0 - film[ 0 ][ c ] );
		const double Rp = film[ 1 ][ c ] / ( 2.0 - film[ 1 ][ c ] );
		if( c == kRayChannel )
		{
			r.Rs = Rs;
			r.Rp = Rp;
		}
		r.residual      = std::max( r.residual, std::fabs( Rp - Rs * Rs ) );
		bool on         = false;
		const double ms = predictedPolarisedR( w, a.eta[ c ], { 1, 0, 0 }, px, py, on );
		const double mp = predictedPolarisedR( w, a.eta[ c ], { 0, 0, 1 }, px, py, on );
		const double rs = ms / ( 2.0 - ms ), rp = mp / ( 2.0 - mp );
		r.modelResidual = std::max( r.modelResidual, std::fabs( rp - rs * rs ) );
		//What float roundoff can do to the measured residual: each film value
		//good to kLightBound relative, through R = R_f / (2 - R_f) and R_s^2.
		const double errS = kLightBound * film[ 0 ][ c ] * 2.0 / ( ( 2.0 - film[ 0 ][ c ] ) * ( 2.0 - film[ 0 ][ c ] ) );
		const double errP = kLightBound * film[ 1 ][ c ] * 2.0 / ( ( 2.0 - film[ 1 ][ c ] ) * ( 2.0 - film[ 1 ][ c ] ) );
		r.floatBound      = std::max( r.floatBound, errP + 2.0 * Rs * errS );
	}
	return r;
}

void fresnelCheck( int W, int H, int fault, bool brewsterOnly )
{
	constexpr double kRowTol   = 0.1;
	constexpr double kRatioTol = 1e-4;
	constexpr double kAbelesTol = 3e-5;
	for( int k = 0; k < static_cast< int >( SheetKind::Count ); ++k )
	{
		const BrewsterResult b = brewster( W, H, fault, k );
		const char* sheet      = NameOf( static_cast< SheetKind >( k ) );
		static const char* const kChannelName[ 3 ] = { "red", "green", "blue" };
		for( int c = 0; c < 3; ++c )
		{
			const std::string who = std::string( "  " ) + sheet + ", " + kChannelName[ c ] + fmt( " (n %.4f)", b.n[ c ] );
			Check( b.found[ c ] && std::fabs( b.nullRow[ c ] - b.predictedRow[ c ] ) <= kRowTol,
			       who + fmt( ": the p ghost's null is at row %.3f, Brewster's angle puts it at %.3f (tolerance %.1f px)", b.nullRow[ c ], b.predictedRow[ c ], kRowTol ) );
			Check( b.found[ c ] && b.ratio[ c ] <= kRatioTol && 3.0 * b.ratioBound[ c ] <= kRatioTol,
			       who + fmt( ": there p/s is %.2g -- p vanishes, s does not (tolerance %.0e, the subsample spread bounds it at %.1g)", b.ratio[ c ], kRatioTol, b.ratioBound[ c ] ) );
		}
		if( brewsterOnly )
			continue;
		const AbelesResult a = abeles( W, H, fault, k );
		const double tol     = kAbelesTol;
		Check( a.residual <= tol && 3.0 * ( a.modelResidual + a.floatBound ) <= tol,
		       std::string( "  " ) + sheet + fmt( ": at 45 degrees R_p = R_s^2 in every channel (green's R_s %.5f, R_p %.6f; worst residual %.1g, tolerance %.0e)", a.Rs, a.Rp, a.residual, tol ) );
	}
	if( brewsterOnly )
		return;

	//s rises with incidence: down the centre column of a 45-degree pane.
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	physics( rig );
	rig.Set( "Polarisation", 1.0f );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( flatField( W, H, kWhite ) );
	rig.Render();
	const ImageF img = rig.PixelsF();
	const World w    = worldFor( asked( rig.plugin ), W, H, static_cast< double >( W ) / H );
	int rows = 0, wrong = 0;
	for( int y = 0; y + 1 < H; ++y )
	{
		if( !pixelOnScreen( w, W / 2, y, 0.002 ) || !pixelOnScreen( w, W / 2, y + 1, 0.002 ) )
			continue;
		++rows;
		//Up the picture the camera ray tilts up and meets the sheet more
		//nearly face on.
		if( !( channel( img, W, W / 2, y + 1, 0 ) < channel( img, W, W / 2, y, 0 ) ) )
			++wrong;
	}
	Check( rows > H / 4 && wrong == 0, fmt( "  s rises monotonically with incidence down the centre column (%.0f rows, %.0f out of order)", rows, wrong ) );
}

/// Polarisation at 45 and 135 degrees: each pixel's ghost against the field
/// at that angle in the picture (the pane's picture x along world x, y along
/// world z), made transverse; and the two are mirror images, column for
/// column, as the rig is.
void angledCheck( int W, int H, int fault )
{
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	physics( rig );
	rig.Set( "Sheet", static_cast< float >( SheetKind::PetFoil ) );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( flatField( W, H, kWhite ) );
	const Asked a = asked( rig.plugin );
	const World w = worldFor( a, W, H, static_cast< double >( W ) / H );
	ImageF img[ 2 ];
	for( int k = 0; k < 2; ++k )
	{
		const Polarisation pol = k == 0 ? Polarisation::Deg45 : Polarisation::Deg135;
		rig.Set( "Polarisation", static_cast< float >( pol ) );
		rig.Render();
		img[ k ]         = rig.PixelsF();
		const double chi = ( k == 0 ? 45.0 : 135.0 ) * kDegree;
		const Vec3 E     = { std::cos( chi ), 0.0, std::sin( chi ) };
		double worst     = 0.0;
		long n           = 0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
			{
				if( !pixelOnScreen( w, x, y, 0.002 ) )
					continue;
				++n;
				for( int c = 0; c < 3; ++c )
				{
					bool on = false;
					worst   = std::max( worst, std::fabs( channel( img[ k ], W, x, y, c ) - predictedPolarisedR( w, a.eta[ c ], E, x, y, on ) ) );
				}
			}
		Check( n > 1000 && worst <= kLightTol,
		       fmt( "  polarised at %.0f degrees: the ghost is R for the field at that angle in the picture, at every pixel (%.0f pixels, worst %.2g", k == 0 ? 45.0 : 135.0, n, worst )
		           + fmt( ", tolerance %.0e)", kLightTol ) );
	}
	//The rotated subsample grid is not its own mirror image, but it agrees
	//with it to second order in the spread: the mirror holds well inside the
	//tolerance, while either angle alone is lopsided.
	double worstMirror = 0.0, lopsided = 0.0;
	for( int y = 0; y < H; ++y )
		for( int x = 0; x < W / 2; ++x )
		{
			if( !pixelOnScreen( w, x, y, 0.002 ) || !pixelOnScreen( w, W - 1 - x, y, 0.002 ) )
				continue;
			for( int c = 0; c < 3; ++c )
			{
				worstMirror = std::max( worstMirror, std::fabs( channel( img[ 0 ], W, x, y, c ) - channel( img[ 1 ], W, W - 1 - x, y, c ) ) );
				lopsided    = std::max( lopsided, std::fabs( channel( img[ 0 ], W, x, y, c ) - channel( img[ 0 ], W, W - 1 - x, y, c ) ) );
			}
		}
	Check( worstMirror <= kLightTol && lopsided > 100.0 * kLightTol,
	       fmt( "  and 135 degrees is 45 degrees' mirror image (worst %.2g, tolerance %.0e), though 45 alone is lopsided by up to %.3f", worstMirror, kLightTol, lopsided ) );
}

int runFresnel()
{
	std::printf( "Fresnel, out of the picture: Brewster's null for p, and Abeles' R_p = R_s^2 at 45 degrees\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		fresnelCheck( r[ 0 ], r[ 1 ], kFaultNone, false );
		angledCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int clockwise = failuresOf( [ & ] { angledCheck( r[ 0 ], r[ 1 ], kFaultClockwise ); } );
		const int cosSwap = failuresOf( [ & ] { fresnelCheck( r[ 0 ], r[ 1 ], kFaultRpCosSwap, true ); } );
		const int swapSP  = failuresOf( [ & ] { fresnelCheck( r[ 0 ], r[ 1 ], kFaultSwapSP, true ); } );
		const int one     = failuresOf( [ & ] { fresnelCheck( r[ 0 ], r[ 1 ], kFaultOneIndex, true ); } );
		Negative( cosSwap > 0, fmt( "r_p with cos(i) and cos(t) swapped (no null) fails %.0f assertion(s)", cosSwap ) );
		Negative( swapSP > 0, fmt( "s and p swapped fails %.0f assertion(s)", swapSP ) );
		Negative( one > 0, fmt( "one index for every channel (no dispersion) fails %.0f assertion(s)", one ) );
		Negative( clockwise > 0, fmt( "the polarisation angle taken clockwise fails %.0f assertion(s)", clockwise ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --double
//---------------------------------------------------------------------------
Vec3 refractInto( Vec3 d, Vec3 n, double eta )
{
	//GLSL's refract( I, N, eta ): N faces the incoming side.
	const double c = rig::dot( n, d );
	const double k = 1.0 - eta * eta * ( 1.0 - c * c );
	return d * eta - n * ( eta * c + std::sqrt( std::max( 0.0, k ) ) );
}

Vec3 reflectOff( Vec3 d, Vec3 n )
{
	return d - n * ( 2.0 * rig::dot( d, n ) );
}

/// Where image k of a thick pane's reflection lands on the floor screen,
/// for one camera ray: k = 0 the front surface, k >= 1 the back surface's
/// k-th, each a round trip of 2 t tan(theta_t) further along the pane.
bool imageLanding( const World& w, Vec3 d, double eta, double thickness, int k, double onePass, double& v )
{
	const PaneHit h = paneRay( w, d );
	if( !h.sheet )
		return false;
	Vec3 nf = w.sheets[ 0 ].normal;
	if( rig::dot( d, nf ) > 0.0 )
		nf = nf * -1.0;
	Vec3 origin = h.P;
	if( k > 0 )
	{
		const Vec3 dt = refractInto( d, nf, 1.0 / eta );
		const Vec3 dr = reflectOff( dt, nf );
		const double depth = onePass * thickness;
		for( int m = 0; m < k; ++m )
		{
			const Vec3 back = origin + dt * ( depth / rig::dot( dt, nf * -1.0 ) );
			origin          = back + dr * ( depth / rig::dot( dr, nf ) );
		}
	}
	const Vec3 rd = reflectOff( d, nf );
	if( rd.y >= 0.0 )
		return false;
	const Vec3 L = origin + rd * ( -origin.y / rd.y );
	v            = ( L.z - w.zMin ) / ( w.zMax - w.zMin );
	return true;
}

void doubleCheck( int W, int H, int fault, const char* fragment = nullptr )
{
	constexpr int kSrcW = 640, kSrcH = 360;
	MixRig rig;
	if( !rig.Init( W, H, InputSpec::Exact( W, H ), InputSpec::Exact( kSrcW, kSrcH ), true, fault, fragment ) )
		return;
	physics( rig );
	rig.Set( "Sheet", static_cast< float >( SheetKind::FloatGlass ) );
	rig.Set( "Thickness", 1.0f );
	const double tint[ 3 ] = { 0.9, 0.75, 0.6 };
	rig.Set( "Tint", static_cast< float >( tint[ 0 ] ) );
	rig.Set( "Tint_Green", static_cast< float >( tint[ 1 ] ) );
	rig.Set( "Tint_Blue", static_cast< float >( tint[ 2 ] ) );
	rig.Set( "Polarisation", 1.0f );//s, at the centre column
	rig.UploadDest( flatField( W, H, kBlack ) );
	const Asked a  = asked( rig.plugin );
	const World w  = worldFor( a, W, H, static_cast< double >( kSrcW ) / kSrcH );
	const double t = a.thickness * 1.0;//a pane's rig size is the world unit

	//1. The weights, at one pixel: Src cut between image k and image k+1, so
	//exactly images 0..k land on white.
	const int px = W / 2, py = H / 2 + H / 12;
	double lo[ 4 ], hi[ 4 ];
	for( int k = 0; k < 4; ++k )
	{
		lo[ k ] = 1e9;
		hi[ k ] = -1e9;
		for( const auto& q : kSub )
		{
			double v = 0.0;
			imageLanding( w, rayAt( w, px + 0.5 + q[ 0 ], py + 0.5 + q[ 1 ] ), a.etaRay, t, k, 1.0, v );
			lo[ k ] = std::min( lo[ k ], v );
			hi[ k ] = std::max( hi[ k ], v );
		}
	}
	const bool rising = lo[ 1 ] > hi[ 0 ];
	double P[ 4 ][ 3 ];
	bool resolvable = true;
	for( int k = 0; k < 4; ++k )
	{
		Image card;
		if( k == 3 )
			card = flatField( kSrcW, kSrcH, kWhite );
		else
		{
			const double gapLo = rising ? hi[ k ] : hi[ k + 1 ];
			const double gapHi = rising ? lo[ k + 1 ] : lo[ k ];
			const int row      = static_cast< int >( std::lround( 0.5 * ( gapLo + gapHi ) * kSrcH ) );
			resolvable         = resolvable && row - gapLo * kSrcH >= 2.0 && gapHi * kSrcH - row >= 2.0;
			card               = edgeCard( kSrcW, kSrcH, row, !rising );
		}
		rig.UploadSrc( card );
		rig.Render();
		const ImageF img = rig.PixelsF();
		for( int c = 0; c < 3; ++c )
			P[ k ][ c ] = channel( img, W, px, py, c );
	}
	Check( resolvable, "  the images are two Src texels or more apart at the measured pixel, so each can be cut out alone" );

	const PaneHit h = paneRay( w, rayAt( w, px + 0.5, py + 0.5 ) );
	double worst1 = 0.0, worst2 = 0.0, worstSum = 0.0;
	for( int c = 0; c < 3; ++c )
	{
		//Each channel crosses at its own refracted angle (the rays, and so
		//the images' places, bend by green's).
		const Fresnel fz = fresnelAt( h.cosi, a.eta[ c ] );
		const double tp  = std::pow( a.tint[ c ], 1.0 / fz.cosT );
		const double W0 = P[ 0 ][ c ], W1 = P[ 1 ][ c ] - P[ 0 ][ c ], W2 = P[ 2 ][ c ] - P[ 1 ][ c ];
		const double w1 = ( 1.0 - W0 ) * ( 1.0 - W0 ) * W0 * tp * tp;
		const double w2 = ( 1.0 - W0 ) * ( 1.0 - W0 ) * W0 * W0 * W0 * tp * tp * tp * tp;
		worst1          = std::max( worst1, std::fabs( W1 / w1 - 1.0 ) );
		worst2          = std::max( worst2, std::fabs( W2 / w2 - 1.0 ) );
		worstSum        = std::max( worstSum, std::fabs( P[ 3 ][ c ] - filmR( W0, tp ) ) );
	}
	//Relative: the subsample spread is second order (<1e-4) and W2, the
	//smallest, is a difference of two floats near 0.1 known to 1e-7.
	constexpr double kRelTol = 1e-3;
	Check( worst1 <= kRelTol, fmt( "  W1 = (1 - W0)^2 W0 tau^2 from the measured W0, tau over the refracted path (worst %.2g relative, tolerance %.0e)", worst1, kRelTol ) );
	Check( worst2 <= kRelTol, fmt( "  W2 = (1 - W0)^2 W0^3 tau^4 (worst %.2g relative, tolerance %.0e)", worst2, kRelTol ) );
	Check( worstSum <= kLightTol, fmt( "  all of them sum to the series' total (worst %.2g, tolerance %.0e)", worstSum, kLightTol ) );

	//2. Where the images land: Src cut at v = 1/2, the steps down the
	//centre column against Snell's 2 t tan(theta_t) along the pane.
	rig.UploadSrc( edgeCard( kSrcW, kSrcH, kSrcH / 2, true ) );
	rig.Render();
	const ImageF img = rig.PixelsF();
	std::vector< double > prof( H );
	for( int y = 0; y < H; ++y )
		prof[ y ] = channel( img, W, px, y, 0 );
	//The row whose centre ray puts image k on the edge, for rays bent by
	//index eta: bracketed between two pixel centres, then bisected. -1 when
	//the edge is not in the frame.
	auto edgeRow = [ & ]( int k, double eta ) {
		auto landingAt = [ & ]( double y, double& v ) { return imageLanding( w, rayAt( w, px + 0.5, y ), eta, t, k, 1.0, v ); };
		double y0 = -1.0, y1 = -1.0;
		for( int j = 0; j + 1 < H && y0 < 0.0; ++j )
		{
			double va, vb;
			if( landingAt( j + 0.5, va ) && landingAt( j + 1.5, vb ) && ( va - 0.5 ) * ( vb - 0.5 ) <= 0.0 )
			{
				y0 = j + 0.5;
				y1 = j + 1.5;
			}
		}
		if( y0 < 0.0 )
			return -1.0;
		double v0 = 0.0;
		landingAt( y0, v0 );
		const bool below = v0 < 0.5;
		for( int it = 0; it < 60; ++it )
		{
			const double ym = 0.5 * ( y0 + y1 );
			double vm       = 0.0;
			landingAt( ym, vm );
			( ( vm < 0.5 ) == below ? y0 : y1 ) = ym;
		}
		return 0.5 * ( y0 + y1 );
	};
	for( int k = 0; k < 2; ++k )
	{
		const double want = edgeRow( k, a.etaRay );
		if( want < 0.0 )
		{
			Check( false, fmt( "  image %.0f's edge is in the frame", k ) );
			continue;
		}
		//What tracing each channel's rays would add: the back image's red and
		//blue edges apart. For the record (AGENTS.md, "Dispersion").
		if( k > 0 && !quiet )
			std::printf( "  note  image %d's red and blue edges would land %.2f px apart if each channel bent its own rays\n", k,
			             std::fabs( edgeRow( k, a.eta[ 0 ] ) - edgeRow( k, a.eta[ 2 ] ) ) );
		//The half-level crossing between the levels two pixels either side.
		const int jb = static_cast< int >( std::floor( want - 2.0 ) ), ja = static_cast< int >( std::floor( want + 2.0 ) );
		double got   = -1.0;
		if( jb >= 0 && ja < H )
		{
			const double mid = 0.5 * ( prof[ jb ] + prof[ ja ] );
			for( int j = jb; j < ja; ++j )
				if( ( prof[ j ] - mid ) * ( prof[ j + 1 ] - mid ) <= 0.0 && prof[ j ] != prof[ j + 1 ] )
				{
					got = j + 0.5 + ( mid - prof[ j ] ) / ( prof[ j + 1 ] - prof[ j ] );
					break;
				}
		}
		constexpr double kStepTol = 0.5;
		Check( got >= 0.0 && std::fabs( got - want ) <= kStepTol,
		       fmt( "  image %.0f's edge is at row %.2f, predicted %.2f (tolerance %.1f px)", k, got, want, kStepTol ) );
	}
}

int runDouble()
{
	std::printf( "a thick pane: the front image, then the back's, each tinted twice more and 2 t tan(theta_t) along\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		doubleCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int onePass  = failuresOf( [ & ] { doubleCheck( r[ 0 ], r[ 1 ], kFaultOnePass ); } );
		const int tintOnce = failuresOf( [ & ] { doubleCheck( r[ 0 ], r[ 1 ], kFaultTintOnce ); } );
		Negative( onePass > 0, fmt( "the back image displaced by one pass, t tan(theta_t), fails %.0f assertion(s)", onePass ) );
		Negative( tintOnce > 0, fmt( "the back image tinted once, not twice, fails %.0f assertion(s)", tintOnce ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --coating
//---------------------------------------------------------------------------
/// One channel of a coated pane at one incidence: the film's s and p
/// reflectance and transmittance, the coat on the side the pane's normal
/// points to (the audience's). `tabulated` lerps the coat's numbers between
/// the two nearest of the plugin's table entries, for the bound on what its
/// table costs. A thick pane's reflection, image by image: the front
/// surface's, then the back's three, the last carrying the series' rest.
struct CoatedFilm
{
	double Rs = 0.0, Rp = 0.0, Ts = 0.0, Tp = 0.0;
	double imageS[ 4 ] = {}, imageP[ 4 ] = {};
};

CoatedFilm coatedFilm( const Asked& a, int c, double cosi, bool coatFirst, bool tabulated = false )
{
	double n = 1.0, k = 0.0;
	CoatIndex( static_cast< CoatingKind >( a.coating ), c, n, k );
	const Fresnel b  = fresnelAt( cosi, a.eta[ c ] );
	const double tau = std::pow( a.tint[ c ], 1.0 / b.cosT );
	Coat co          = coatAt( cosi, n, k, a.coatNm, a.eta[ c ], kChannelNm[ c ] );
	if( tabulated )
	{
		const double x = std::clamp( cosi, 0.0, 1.0 ) * ( coat::kSize - 1 );
		const int i    = std::min( static_cast< int >( std::floor( x ) ), coat::kSize - 2 );
		const double f = x - i;
		const Coat lo  = coatAt( static_cast< double >( i ) / ( coat::kSize - 1 ), n, k, a.coatNm, a.eta[ c ], kChannelNm[ c ] );
		const Coat hi  = coatAt( static_cast< double >( i + 1 ) / ( coat::kSize - 1 ), n, k, a.coatNm, a.eta[ c ], kChannelNm[ c ] );
		auto lerp      = [ & ]( double Coat::* m ) { co.*m = lo.*m + f * ( hi.*m - lo.*m ); };
		for( auto m : { &Coat::Rs, &Coat::Rp, &Coat::Ris, &Coat::Rip, &Coat::Ts, &Coat::Tp, &Coat::Tis, &Coat::Tip } )
			lerp( m );
	}
	//Met coat first, the coat is F; met from behind, it is B, from inside,
	//and the light leaves through it into the air.
	const Faces s = coatFirst ? Faces { co.Rs, co.Ris, co.Ts, b.Rs, 1.0 - b.Rs } : Faces { b.Rs, b.Rs, 1.0 - b.Rs, co.Ris, co.Tis };
	const Faces p = coatFirst ? Faces { co.Rp, co.Rip, co.Tp, b.Rp, 1.0 - b.Rp } : Faces { b.Rp, b.Rp, 1.0 - b.Rp, co.Rip, co.Tip };
	CoatedFilm out { slabR( s, tau ), slabR( p, tau ), slabT( s, tau ), slabT( p, tau ) };
	auto images = [ & ]( const Faces& f, double* img ) {
		const double echo = f.RFi * f.RBi * tau * tau;
		img[ 0 ]          = f.RF;
		img[ 1 ]          = f.TF * f.TF * f.RBi * tau * tau;
		img[ 2 ]          = img[ 1 ] * echo;
		img[ 3 ]          = img[ 2 ] * echo / ( 1.0 - echo );
	};
	images( s, out.imageS );
	images( p, out.imageP );
	return out;
}

/// What a coated pane shows at a pixel.
enum class Seen
{
	Ghost,///< a white screen's reflection, Dest black, under the source field E (zero: unpolarised)
	Stage,///< the stage's transmittance
	Spill,///< the reflectance of the spill (per unit Spill), Src black
};

/// The mean of a pixel's four subsamples, per channel; false where one does
/// not fit the measurement: a ghost needs every reflection on the screen, the
/// spill every reflection clear of it. A thick pane's images are followed as
/// the renderer states it follows rays: only while one could still deliver
/// more than the prune weight, in its brightest channel and polarisation.
bool coatedPixel( const World& w, const Asked& a, Seen what, Vec3 E, int x, int y, double value[ 3 ], bool tabulated = false )
{
	//A thick pane's later images land up to 3 x 2 t tan(theta_t) < 6 t
	//further along: inside the screen too, by this margin.
	const double kMargin = 0.002 + 8.0 * a.thickness;
	double sum[ 3 ]      = { 0.0, 0.0, 0.0 };
	for( const auto& q : kSub )
	{
		const Vec3 d    = rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] );
		const PaneHit h = paneRay( w, d );
		if( !h.sheet )
		{
			if( what != Seen::Stage )
				return false;
			for( double& v : sum )
				v += 1.0;
			continue;
		}
		const Vec3 n = w.sheets[ 0 ].normal;
		CoatedFilm f[ 3 ];
		for( int c = 0; c < 3; ++c )
			f[ c ] = coatedFilm( a, c, h.cosi, rig::dot( d, n ) < 0.0, tabulated );
		if( what == Seen::Stage )
		{
			for( int c = 0; c < 3; ++c )
				sum[ c ] += 0.5 * ( f[ c ].Ts + f[ c ].Tp );
			continue;
		}
		if( what == Seen::Spill )
		{
			const bool clear = !h.reaches || h.u < -kMargin || h.u > 1.0 + kMargin || h.v < -kMargin || h.v > 1.0 + kMargin;
			if( !clear )
				return false;
		}
		else if( !h.onScreen || h.u < kMargin || h.u > 1.0 - kMargin || h.v < kMargin || h.v > 1.0 - kMargin )
			return false;
		double fs = 0.5;
		if( what == Seen::Ghost && rig::dot( E, E ) > 0.0 )
		{
			const Vec3 nf = rig::dot( d, n ) > 0.0 ? n * -1.0 : n;
			const Vec3 s  = rig::normalize( rig::cross( d, nf ) );
			const Vec3 e  = E - h.reflected * rig::dot( E, h.reflected );
			fs            = rig::dot( e, s ) * rig::dot( e, s ) / rig::dot( e, e );
		}
		if( a.thickness <= 0.0 )
		{
			for( int c = 0; c < 3; ++c )
				sum[ c ] += fs * f[ c ].Rs + ( 1.0 - fs ) * f[ c ].Rp;
			continue;
		}
		for( int k = 0; k < 4; ++k )
		{
			double reach = 0.0;
			for( int c = 0; c < 3; ++c )
				reach = std::max( { reach, f[ c ].imageS[ k ], f[ c ].imageP[ k ] } );
			//Within float roundoff of the line, the renderer may decide either
			//way: no prediction.
			if( std::fabs( reach / a.prune - 1.0 ) < 1e-4 )
				return false;
			if( reach > a.prune )
				for( int c = 0; c < 3; ++c )
					sum[ c ] += fs * f[ c ].imageS[ k ] + ( 1.0 - fs ) * f[ c ].imageP[ k ];
		}
	}
	for( int c = 0; c < 3; ++c )
		value[ c ] = 0.25 * sum[ c ];
	return true;
}

/// The harness's coat against closed forms, and the plugin's CPU Airy sum
/// against the harness's transfer matrix. No GPU.
void coatModelCheck()
{
	double worstBare = 0.0, worstLossless = 0.0, worstRecip = 0.0, worstAiry = 0.0;
	const double cosines[] = { 1.0, 0.9, 0.7071067811865476, 0.5, 0.2, 0.05 };
	for( int sk = 0; sk < static_cast< int >( SheetKind::Count ); ++sk )
		for( int c = 0; c < 3; ++c )
		{
			const double ns = ChannelIndex( static_cast< SheetKind >( sk ), c );
			for( double ci : cosines )
			{
				//No layer at all is the bare surface, from either side.
				const Fresnel b = fresnelAt( ci, ns );
				const Coat z    = coatAt( ci, 2.0, 0.5, 0.0, ns, kChannelNm[ c ] );
				worstBare       = std::max( { worstBare, std::fabs( z.Rs - b.Rs ), std::fabs( z.Rp - b.Rp ), std::fabs( z.Ris - b.Rs ), std::fabs( z.Rip - b.Rp ),
				                              std::fabs( z.Ts - ( 1.0 - b.Rs ) ), std::fabs( z.Tp - ( 1.0 - b.Rp ) ) } );
				for( int kind = 1; kind < static_cast< int >( CoatingKind::Count ); ++kind )
				{
					double n, k;
					CoatIndex( static_cast< CoatingKind >( kind ), c, n, k );
					for( double param : { 0.25, 0.5, 1.0 } )
					{
						const double d = CoatThicknessNm( static_cast< CoatingKind >( kind ), static_cast< float >( param ) );
						const Coat co  = coatAt( ci, n, k, d, ns, kChannelNm[ c ] );
						//Reciprocity: the transmittance is the same both ways.
						worstRecip = std::max( { worstRecip, std::fabs( co.Ts - co.Tis ), std::fabs( co.Tp - co.Tip ) } );
						if( kind == static_cast< int >( CoatingKind::TitaniumDioxide ) )
							worstLossless = std::max( { worstLossless, std::fabs( co.Rs + co.Ts - 1.0 ), std::fabs( co.Rp + co.Tp - 1.0 ),
							                            std::fabs( co.Ris - co.Rs ), std::fabs( co.Rip - co.Rp ) } );
						const coat::Surface s = coat::At( ci, coat::Complex( n, k ), d, ns, kChannelNm[ c ] );
						worstAiry             = std::max( { worstAiry, std::fabs( s.Rs - co.Rs ), std::fabs( s.Rp - co.Rp ), std::fabs( s.Ris - co.Ris ),
						                                    std::fabs( s.Rip - co.Rip ), std::fabs( s.Ts - co.Ts ), std::fabs( s.Tp - co.Tp ) } );
					}
				}
			}
		}
	Check( worstBare <= 1e-12, fmt( "  a layer of no thickness is the bare surface, s and p, from either side (worst %.1g)", worstBare ) );
	Check( worstRecip <= 1e-12, fmt( "  either coat transmits the same both ways, as reciprocity requires (worst %.1g)", worstRecip ) );
	//TiO2's k, 5.4e-6 at most (blue, toward its UV edge), absorbs under 1e-4
	//of the light through 112 nm.
	Check( worstLossless <= 1e-4, fmt( "  titanium dioxide, all but clear: R + T = 1 and R is the same from either side, to its absorption (worst %.1g, bound 1e-4)", worstLossless ) );

	//Face on, a quarter wave is ((n_s - n_1^2) / (n_s + n_1^2))^2; a half wave
	//is absent.
	{
		double n, k;
		CoatIndex( CoatingKind::TitaniumDioxide, kRayChannel, n, k );
		const double ns  = ChannelIndex( SheetKind::FloatGlass, kRayChannel );
		const double lam = kChannelNm[ kRayChannel ];
		const Coat q     = coatAt( 1.0, n, 0.0, lam / ( 4.0 * n ), ns, lam );
		const Coat hw    = coatAt( 1.0, n, 0.0, lam / ( 2.0 * n ), ns, lam );
		const double qw = std::pow( ( ns - n * n ) / ( ns + n * n ), 2.0 ), bare = std::pow( ( ns - 1.0 ) / ( ns + 1.0 ), 2.0 );
		Check( std::fabs( q.Rs - qw ) <= 1e-12 && std::fabs( q.Rp - qw ) <= 1e-12,
		       fmt( "  face on, a quarter wave of titanium dioxide on float glass reflects ((n_s - n^2)/(n_s + n^2))^2 = %.5f (got %.5f)", qw, q.Rs ) );
		Check( std::fabs( hw.Rs - bare ) <= 1e-12, fmt( "  and a half wave is absent: the bare glass's %.5f (got %.5f)", bare, hw.Rs ) );
		Check( std::fabs( CoatThicknessNm( CoatingKind::TitaniumDioxide, 0.5f ) * 4.0 * n / lam - 1.0 ) <= 1e-6,
		       fmt( "  Coat Thickness 0.5 of titanium dioxide is that quarter wave, %.1f nm", lam / ( 4.0 * n ) ) );
	}
	//Thick, aluminium is the bulk metal: |(1 - N) / (1 + N)|^2 face on.
	{
		double n, k;
		CoatIndex( CoatingKind::Aluminium, kRayChannel, n, k );
		const Coat thick  = coatAt( 1.0, n, k, 200.0, 1.5, kChannelNm[ kRayChannel ] );
		const double bulk = std::norm( ( 1.0 - std::complex< double >( n, -k ) ) / ( 1.0 + std::complex< double >( n, -k ) ) );
		const Coat thin   = coatAt( 1.0, n, k, 5.0, 1.5, kChannelNm[ kRayChannel ] );
		Check( std::fabs( thick.Rs - bulk ) <= 1e-9 && thick.Ts < 1e-9,
		       fmt( "  200 nm of aluminium is the bulk metal, R = |(1 - N)/(1 + N)|^2 = %.4f, and opaque (got %.4f)", bulk, thick.Rs ) );
		Check( thin.Rs + thin.Ts < 0.9 && thin.Rs - thin.Ris > 0.02,
		       fmt( "  5 nm of it absorbs (R %.3f + T %.3f) and reflects more from the air than from the glass (%.3f)", thin.Rs, thin.Ts, thin.Ris ) );
		bool metal = true, clear = true;
		for( int c = 0; c < 3; ++c )
		{
			double an, ak, tn, tk;
			CoatIndex( CoatingKind::Aluminium, c, an, ak );
			CoatIndex( CoatingKind::TitaniumDioxide, c, tn, tk );
			metal = metal && ak > 4.0 * an;
			clear = clear && tk < 1e-5 && tn > 2.3 && tn < 2.8;
		}
		Check( metal && clear, "  the tabulated indices are a metal's (k > 4 n) and a clear high-index dielectric's (n 2.3 to 2.8, k < 1e-5)" );
	}
	Check( worstAiry <= 1e-12, fmt( "  the plugin's Airy sum (Coating.cpp) agrees with this transfer matrix, every sheet, coat, channel and angle (worst %.1g)", worstAiry ) );

	//The amplitudes, carried into Born & Wolf's convention: they give the
	//power the matrix gives, the bare surface's signs with no layer, the
	//same t both ways, and the plugin's s-p cross terms -- which carry the
	//phase a polarised source needs through more than one interaction.
	double worstPower = 0.0, worstBareAmp = 0.0, worstRecipAmp = 0.0, worstCross = 0.0;
	for( int sk = 0; sk < static_cast< int >( SheetKind::Count ); ++sk )
		for( int c = 0; c < 3; ++c )
		{
			const double ns = ChannelIndex( static_cast< SheetKind >( sk ), c );
			for( double ci : cosines )
			{
				const Amp z = coatAmp( ci, 2.0, 0.5, 0.0, ns, kChannelNm[ c ] ), b = bareAmp( ci, ns );
				worstBareAmp = std::max( { worstBareAmp, std::abs( z.rs - b.rs ), std::abs( z.rp - b.rp ), std::abs( z.ris - b.ris ), std::abs( z.rip - b.rip ),
				                           std::abs( z.ts - b.ts ), std::abs( z.tp - b.tp ) } );
				for( int kind = 1; kind < static_cast< int >( CoatingKind::Count ); ++kind )
				{
					double n, k;
					CoatIndex( static_cast< CoatingKind >( kind ), c, n, k );
					for( double param : { 0.25, 0.5, 1.0 } )
					{
						const double d        = CoatThicknessNm( static_cast< CoatingKind >( kind ), static_cast< float >( param ) );
						const Amp am          = coatAmp( ci, n, k, d, ns, kChannelNm[ c ] );
						const Coat co         = coatAt( ci, n, k, d, ns, kChannelNm[ c ] );
						const coat::Surface s = coat::At( ci, coat::Complex( n, k ), d, ns, kChannelNm[ c ] );
						worstPower    = std::max( { worstPower, std::fabs( std::norm( am.rs ) - co.Rs ), std::fabs( std::norm( am.rip ) - co.Rip ), std::fabs( std::norm( am.ts ) - co.Ts ),
						                            std::fabs( std::norm( am.tp ) - co.Tp ) } );
						worstRecipAmp = std::max( { worstRecipAmp, std::abs( am.ts - am.tis ), std::abs( am.tp - am.tip ) } );
						worstCross    = std::max( { worstCross, std::abs( std::conj( am.rs ) * am.rp - s.c ), std::abs( std::conj( am.ris ) * am.rip - s.ci ),
						                            std::abs( std::conj( am.ts ) * am.tp - s.g ) } );
					}
				}
			}
		}
	Check( worstPower <= 1e-12 && worstBareAmp <= 1e-12 && worstRecipAmp <= 1e-12,
	       fmt( "  carried into Born & Wolf's convention, the amplitudes give the matrix's powers, the bare surface's signs, and one t both ways (worst %.1g)", std::max( { worstPower, worstBareAmp, worstRecipAmp } ) ) );
	Check( worstCross <= 1e-12, fmt( "  and the plugin's s-p cross terms, conj( x_s ) x_p, reflected either way and transmitted (worst %.1g)", worstCross ) );
}

struct CoatCase
{
	SheetKind sheet;
	CoatingKind coating;
	float thickness;     ///< Coat Thickness, 0..1
	float sheetThickness;///< Thickness, 0..1: a thick pane's images sum to the film's R
};

/// The coated pane, rendered from the audience (the coat's side) and from
/// behind, against coatedPixel: the ghost unpolarised and under both
/// polarisations, the stage's transmittance, and from behind the spill's
/// reflection, which meets the coat from inside the sheet.
void coatingCheck( int W, int H, int fault, const std::vector< CoatCase >& cases, bool frontOnly, bool backOnly )
{
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	//Every pixel is predicted in double through a transfer matrix; a grid of
	//160 x 90 of them covers the pane.
	const int step = std::max( 1, W / 160 );
	for( const CoatCase& cc : cases )
	{
		physics( rig );
		rig.Set( "Sheet", static_cast< float >( cc.sheet ) );
		rig.Set( "Coating", static_cast< float >( cc.coating ) );
		rig.Set( "Coat Thickness", cc.thickness );
		rig.Set( "Thickness", cc.sheetThickness );
		const Asked a       = asked( rig.plugin );
		const World front   = worldFor( a, W, H, static_cast< double >( W ) / H );
		const std::string who = std::string( "  " ) + NameOf( cc.coating ) + fmt( " %.1f nm on ", a.coatNm ) + NameOf( cc.sheet )
		                        + ( a.thickness > 0.0 ? fmt( ", %.0f%% thick", 100.0 * a.thickness ) : std::string() );
		const bool lossless   = cc.coating == CoatingKind::TitaniumDioxide;
		double worstLerp      = 0.0;

		auto measure = [ & ]( const World& w, Seen what, Vec3 E, const ImageF& img, double scale, double& worst, long& n, std::vector< double >* keep ) {
			worst = 0.0;
			n     = 0;
			if( keep )
				keep->assign( static_cast< size_t >( W ) * H * 3, -1.0 );
			for( int y = 0; y < H; y += step )
				for( int x = 0; x < W; x += step )
				{
					double want[ 3 ], tab[ 3 ];
					if( !coatedPixel( w, a, what, E, x, y, want ) )
						continue;
					coatedPixel( w, a, what, E, x, y, tab, true );
					for( int c = 0; c < 3; ++c )
					{
						worstLerp        = std::max( worstLerp, scale * std::fabs( tab[ c ] - want[ c ] ) );
						const double got = channel( img, W, x, y, c );
						worst            = std::max( worst, std::fabs( got - scale * want[ c ] ) );
						if( keep )
							( *keep )[ ( static_cast< size_t >( y ) * W + x ) * 3 + c ] = got;
						++n;
					}
				}
		};

		if( !backOnly )
		{
			rig.UploadDest( flatField( W, H, kBlack ) );
			rig.UploadSrc( flatField( W, H, kWhite ) );
			double worstGhost = 0.0;
			long nGhost       = 0;
			std::vector< double > R, T;
			static const char* const kPol[ 3 ] = { "unpolarised", "Horizontal", "Vertical" };
			const Vec3 fields[ 3 ]             = { { 0, 0, 0 }, { 1, 0, 0 }, { 0, 0, 1 } };
			std::string worstPol;
			for( int pol = 0; pol < 3; ++pol )
			{
				rig.Set( "Polarisation", static_cast< float >( pol ) );
				rig.Render();
				double worst;
				long n;
				measure( front, Seen::Ghost, fields[ pol ], rig.PixelsF(), 1.0, worst, n, pol == 0 ? &R : nullptr );
				nGhost += n;
				if( worst >= worstGhost )
				{
					worstGhost = worst;
					worstPol   = kPol[ pol ];
				}
			}
			rig.Set( "Polarisation", 0.0f );
			Check( nGhost > 1000 && worstGhost <= kLightTol,
			       who + fmt( ", from the audience: the ghost, unpolarised and polarised both ways, is the coated film's R (%.0f samples, worst %.2g ", nGhost, worstGhost ) + worstPol
			           + fmt( ", tolerance %.0e)", kLightTol ) );

			rig.UploadDest( flatField( W, H, kWhite ) );
			rig.UploadSrc( flatField( W, H, kBlack ) );
			rig.Render();
			double worstT;
			long nT;
			measure( front, Seen::Stage, {}, rig.PixelsF(), 1.0, worstT, nT, &T );
			Check( nT > 1000 && worstT <= kLightTol, who + fmt( ": the stage through it is the coated film's T (%.0f samples, worst %.2g, tolerance %.0e)", nT, worstT, kLightTol ) );

			//R + T where both were measured: short of 1 by the model's
			//absorption -- a metal's, or titanium dioxide's next to nothing.
			double worstSum = 0.0, leastA = 1.0, mostA = 0.0;
			long nSum       = 0;
			for( size_t i = 0; i < R.size(); ++i )
				if( R[ i ] >= 0.0 && T[ i ] >= 0.0 )
				{
					const int c = static_cast< int >( i % 3 ), x = static_cast< int >( ( i / 3 ) % W ), y = static_cast< int >( i / 3 / W );
					double r[ 3 ], t[ 3 ];
					coatedPixel( front, a, Seen::Ghost, {}, x, y, r );
					coatedPixel( front, a, Seen::Stage, {}, x, y, t );
					const double A = 1.0 - R[ i ] - T[ i ];
					worstSum       = std::max( worstSum, std::fabs( A - ( 1.0 - r[ c ] - t[ c ] ) ) );
					leastA         = std::min( leastA, A );
					mostA          = std::max( mostA, A );
					++nSum;
				}
			if( lossless )
				Check( nSum > 1000 && worstSum <= 2.0 * kLightTol && mostA < kLightTol,
				       who + fmt( ": all but clear, R + T = 1 (it absorbs %.1g at most, as the model has it; %.0f samples, worst %.2g, tolerance %.0e)", std::max( mostA, 0.0 ), nSum, worstSum, 2.0 * kLightTol ) );
			else
				Check( nSum > 1000 && worstSum <= 2.0 * kLightTol && leastA > 0.02,
				       who + fmt( ": a metal, it absorbs %.3f to %.3f, as the model has it", leastA, mostA ) + fmt( " (%.0f samples, worst %.2g, tolerance %.0e)", nSum, worstSum, 2.0 * kLightTol ) );
		}

		if( !frontOnly )
		{
			rig.Set( "Azimuth", ParamForAzimuth( kPi ) );
			rig.Set( "Spill", ParamForSpill( kSpillMax ) );
			const Asked b      = asked( rig.plugin );
			const World behind = worldFor( b, W, H, static_cast< double >( W ) / H );
			rig.UploadDest( flatField( W, H, kBlack ) );
			rig.UploadSrc( flatField( W, H, kBlack ) );
			rig.Render();
			double worstR;
			long nR;
			measure( behind, Seen::Spill, {}, rig.PixelsF(), b.spill, worstR, nR, nullptr );
			//How much the inside view differs from the outside's, at the
			//centre of the frame: what the symmetric-coat control removes.
			const PaneHit h  = paneRay( behind, rayAt( behind, 0.5 * W, 0.5 * H ) );
			const CoatedFilm in = coatedFilm( b, kRayChannel, h.cosi, false ), out = coatedFilm( b, kRayChannel, h.cosi, true );
			Check( nR > 1000 && worstR <= kLightTol,
			       who + fmt( ", from behind: the spill's reflection, which meets the coat from inside, is the film's R that way (%.0f samples, worst %.2g, tolerance %.0e;", nR, worstR, kLightTol )
			           + fmt( " at the centre %.4f, %.4f from the front)", 0.5 * ( in.Rs + in.Rp ), 0.5 * ( out.Rs + out.Rp ) ) );
			rig.Set( "Spill", 0.0f );
			rig.UploadDest( flatField( W, H, kWhite ) );
			rig.Render();
			double worstT;
			long nT;
			measure( behind, Seen::Stage, {}, rig.PixelsF(), 1.0, worstT, nT, nullptr );
			Check( nT > 1000 && worstT <= kLightTol, who + fmt( ": and the stage through it is the same T as from the front (%.0f samples, worst %.2g, tolerance %.0e)", nT, worstT, kLightTol ) );
			rig.Set( "Azimuth", ParamForAzimuth( 0.0 ) );
		}
		Check( 3.0 * worstLerp <= kLightTol, who + fmt( ": the plugin's table, lerped, is within %.1g of the exact coat, a third of the tolerance or less", worstLerp ) );
	}
}

const std::vector< CoatCase > kCoatCases = {
	{ SheetKind::FloatGlass, CoatingKind::Aluminium, 0.5f, 0.0f },
	{ SheetKind::FloatGlass, CoatingKind::Aluminium, 1.0f, 0.0f },
	{ SheetKind::FloatGlass, CoatingKind::TitaniumDioxide, 0.5f, 0.0f },
	{ SheetKind::FloatGlass, CoatingKind::TitaniumDioxide, 0.75f, 0.0f },
	{ SheetKind::PetFoil, CoatingKind::Aluminium, 0.5f, 0.0f },
	{ SheetKind::PetFoil, CoatingKind::TitaniumDioxide, 0.5f, 0.0f },
	{ SheetKind::FloatGlass, CoatingKind::Aluminium, 0.5f, 0.25f },
};

int runCoating()
{
	std::printf( "a coated sheet: a metal or a clear high-index layer, thin enough to interfere, on the audience's side\n\n" );
	std::printf( "  the model\n" );
	coatModelCheck();
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		coatingCheck( r[ 0 ], r[ 1 ], kFaultNone, kCoatCases, false, false );
		const std::vector< CoatCase > metal = { { SheetKind::FloatGlass, CoatingKind::Aluminium, 0.5f, 0.0f } };
		const std::vector< CoatCase > clear = { { SheetKind::FloatGlass, CoatingKind::TitaniumDioxide, 0.5f, 0.0f } };
		const int symmetric  = failuresOf( [ & ] { coatingCheck( r[ 0 ], r[ 1 ], kFaultCoatSymmetric, metal, false, true ); } );
		const int incoherent = failuresOf( [ & ] { coatingCheck( r[ 0 ], r[ 1 ], kFaultCoatIncoherent, clear, true, false ); } );
		Negative( symmetric > 0, fmt( "a metal coat that reflects the same from inside as from the air fails %.0f assertion(s)", symmetric ) );
		Negative( incoherent > 0, fmt( "the coat's two faces added in intensity, not amplitude, fails %.0f assertion(s)", incoherent ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --falloff
//---------------------------------------------------------------------------
/// The pane's ghost of a white screen under a Viewing Angle: each
/// subsample's film R, times the screen's luminance toward the ray that
/// reaches it, cos^p of that ray's angle off the screen's normal, with p
/// what halves it at half the Viewing Angle.
void falloffCheck( int W, int H, int fault )
{
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	physics( rig );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( flatField( W, H, kWhite ) );
	for( double full : { 180.0, 120.0, 60.0 } )
	{
		rig.Set( "Viewing Angle", ParamForViewAngle( full * kDegree ) );
		const Asked a = asked( rig.plugin );
		const World w = worldFor( a, W, H, static_cast< double >( W ) / H );
		//cos( half )^p = 1/2; a Lambertian screen, 180 degrees, has p = 0.
		const double half = 0.5 * a.viewAngle;
		const double p    = half >= 0.5 * kPi - 1e-9 ? 0.0 : std::log( 0.5 ) / std::log( std::cos( half ) );
		rig.Render();
		const ImageF img = rig.PixelsF();
		double worst = 0.0, least = 1.0, most = 0.0;
		long n       = 0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
			{
				if( !pixelOnScreen( w, x, y, 0.002 ) )
					continue;
				++n;
				for( int c = 0; c < 3; ++c )
				{
					double want = 0.0, lambert = 0.0;
					for( const auto& q : kSub )
					{
						const PaneHit h = paneRay( w, rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] ) );
						const Fresnel f = fresnelAt( h.cosi, a.eta[ c ] );
						const double R  = 0.5 * ( filmR( f.Rs ) + filmR( f.Rp ) );
						//The screen's normal is vertical, up or down as it faces.
						want += 0.25 * R * std::pow( std::fabs( h.reflected.y ), p );
						lambert += 0.25 * R;
					}
					worst = std::max( worst, std::fabs( channel( img, W, x, y, c ) - want ) );
					least = std::min( least, want / lambert );
					most  = std::max( most, want / lambert );
				}
			}
		Check( n > 1000 && worst <= kLightTol,
		       fmt( "  Viewing Angle %.0f degrees (p %.2f): the ghost is the film's R x cos^p off the screen's normal, %.2f to %.2f of a Lambertian's", full, p, least, most )
		           + fmt( " (%.0f pixels, worst %.2g, tolerance %.0e)", n, worst, kLightTol ) );
	}
}

int runFalloff()
{
	std::printf( "the screen's angular falloff: luminance cos^p of the angle off its normal, half at half the Viewing Angle\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		falloffCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int off = failuresOf( [ & ] { falloffCheck( r[ 0 ], r[ 1 ], kFaultFalloffOff ); } );
		Negative( off > 0, fmt( "the falloff ignored (every screen Lambertian) fails %.0f assertion(s)", off ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --polarised
//---------------------------------------------------------------------------
struct PolCase
{
	int sides;
	CoatingKind coating;
	double elevationDeg;
	MountKind mount = MountKind::Below;
};

/// The pyramid's light, every polarisation, against the harness's own trace
/// (pyramidLight): a ray that crosses one face and reflects off another meets
/// two planes of incidence, so what the second does depends on the
/// polarisation the first left -- the plugin carries it, as Q.
void polarisedCheck( int W, int H, int fault, const std::vector< PolCase >& cases )
{
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	for( const PolCase& pc : cases )
	{
		physics( rig );
		rig.Set( "Rig", static_cast< float >( RigKind::Pyramid ) );
		rig.Set( "Sides", pc.sides == 4 ? 0.0f : 1.0f );
		rig.Set( "Screen", static_cast< float >( ScreenKind::AsIs ) );
		rig.Set( "Sheet", static_cast< float >( SheetKind::Acrylic ) );
		rig.Set( "Coating", static_cast< float >( pc.coating ) );
		rig.Set( "Coat Thickness", 0.5f );
		rig.Set( "Elevation", ParamForElevation( pc.elevationDeg * kDegree ) );
		rig.Set( "Mount", static_cast< float >( pc.mount ) );
		rig.UploadDest( flatField( W, H, kBlack ) );
		rig.UploadSrc( flatField( W, H, kWhite ) );
		const Asked a = asked( rig.plugin );
		const World w = worldFor( a, W, H, static_cast< double >( W ) / H );

		//The picture's axes on the screen, As Is (pyramidScreenPoint): y
		//along world -z, x along world x below and -x overhead. Each
		//option's field at its angle in them.
		const Vec3 px = { w.above ? -1.0 : 1.0, 0, 0 }, py = { 0, 0, -1 };
		const int kOptions = static_cast< int >( Polarisation::Count );
		std::vector< Vec3 > fields( kOptions, Vec3 { 0, 0, 0 } );
		const char* names[ 5 ] = { "None", "Horizontal", "Vertical", "45", "135" };
		const double angles[ 5 ] = { 0.0, 0.0, 90.0, 45.0, 135.0 };
		for( int k = 1; k < kOptions; ++k )
			fields[ k ] = px * std::cos( angles[ k ] * kDegree ) + py * std::sin( angles[ k ] * kDegree );
		std::vector< ImageF > img( kOptions );
		for( int k = 0; k < kOptions; ++k )
		{
			rig.Set( "Polarisation", static_cast< float >( k ) );
			rig.Render();
			img[ k ] = rig.PixelsF();
		}

		const int step = std::max( 1, W / 80 );
		std::vector< double > worst( kOptions, 0.0 );
		double spread = 0.0, brightest = 0.0;
		long n = 0, skipped = 0;
		std::vector< double > one, sum;
		for( int y = 0; y < H; y += step )
			for( int x = 0; x < W; x += step )
			{
				sum.assign( kOptions * 3, 0.0 );
				bool ok = true;
				for( const auto& q : kSub )
				{
					if( !pyramidLight( w, a, rayAt( w, x + 0.5 + q[ 0 ], y + 0.5 + q[ 1 ] ), fields, one ) )
					{
						ok = false;
						break;
					}
					for( size_t i = 0; i < one.size(); ++i )
						sum[ i ] += 0.25 * one[ i ];
				}
				if( !ok )
				{
					++skipped;
					continue;
				}
				++n;
				for( int k = 0; k < kOptions; ++k )
					for( int c = 0; c < 3; ++c )
						worst[ k ] = std::max( worst[ k ], std::fabs( channel( img[ k ], W, x, y, c ) - sum[ k * 3 + c ] ) );
				for( int c = 0; c < 3; ++c )
				{
					spread    = std::max( spread, std::fabs( sum[ 1 * 3 + c ] - sum[ 2 * 3 + c ] ) );
					brightest = std::max( brightest, sum[ c ] );
				}
			}
		int worstK = 0;
		for( int k = 1; k < kOptions; ++k )
			if( worst[ k ] > worst[ worstK ] )
				worstK = k;
		const std::string who = fmt( "  %.0f-sided pyramid", pc.sides ) + ( w.above ? ", apex up, " : ", " ) + NameOf( pc.coating ) + fmt( ", elevation %.0f", pc.elevationDeg );
		Check( n > 1000 && worst[ worstK ] <= kLightTol,
		       who + fmt( ": every polarisation's light is the 3D trace's (%.0f pixels, %.0f within roundoff of an edge skipped; worst %.2g", n, skipped, worst[ worstK ] ) + ", " + names[ worstK ]
		           + fmt( ", tolerance %.0e)", kLightTol ) );
		Check( spread > 100.0 * kLightTol && brightest > 0.05,
		       who + fmt( ": and polarisation shows -- Horizontal and Vertical differ by up to %.3f (the brightest pixel %.3f)", spread, brightest ) );
	}
}

int runPolarised()
{
	std::printf( "polarised light through the pyramid: every face carries on the polarisation the last one left\n" );
	const std::vector< PolCase > cases = {
		{ 4, CoatingKind::None, 0.0 },
		{ 4, CoatingKind::Aluminium, 0.0 },
		{ 4, CoatingKind::TitaniumDioxide, 0.0 },
		{ 3, CoatingKind::None, 0.0 },
		{ 4, CoatingKind::Aluminium, 25.0 },
		{ 4, CoatingKind::Aluminium, 10.0, MountKind::Above },
	};
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		polarisedCheck( r[ 0 ], r[ 1 ], kFaultNone, cases );
		const int lastOnly = failuresOf( [ & ] { polarisedCheck( r[ 0 ], r[ 1 ], kFaultLastOnly, { cases[ 0 ], cases[ 1 ] } ); } );
		Negative( lastOnly > 0, fmt( "the polarisation forgotten at every face but the one nearest the screen (v0.1.0) fails %.0f assertion(s)", lastOnly ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --geometry
//---------------------------------------------------------------------------
struct View
{
	double angle, elevation, azimuth;
	MountKind mount = MountKind::Below;
};

const std::vector< Dot > kCorners = { { 0.2, 0.2 }, { 0.8, 0.2 }, { 0.2, 0.8 }, { 0.8, 0.8 }, { 0.62, 0.55 } };

/// Every dot of kCorners measured and predicted for one view. Indices
/// follow kCorners: 0 BL, 1 BR, 2 TL, 3 TR, 4 the orientation dot.
struct DotFit
{
	bool visible[ 5 ] = {};///< predicted in view
	bool found[ 5 ]   = {};///< and measured there
	double gx[ 5 ] = {}, gy[ 5 ] = {}, px[ 5 ] = {}, py[ 5 ] = {}, tol[ 5 ] = {};
};

DotFit fitDots( int W, int H, int fault, const View& v )
{
	DotFit fit;
	constexpr int kSrcW = 640, kSrcH = 360, kSide = 10;
	MixRig rig;
	if( !rig.Init( W, H, InputSpec::Exact( W, H ), InputSpec::Exact( kSrcW, kSrcH ), true, fault ) )
		return fit;
	physics( rig );
	rig.Set( "Sheet Angle", ParamForSheetAngle( v.angle * kDegree ) );
	rig.Set( "Elevation", ParamForElevation( v.elevation * kDegree ) );
	rig.Set( "Azimuth", ParamForAzimuth( v.azimuth * kDegree ) );
	rig.Set( "Mount", static_cast< float >( v.mount ) );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( dotsCard( kSrcW, kSrcH, kCorners, kSide ) );
	rig.Render();
	const ImageF img = rig.PixelsF();
	const World w    = worldFor( asked( rig.plugin ), W, H, static_cast< double >( kSrcW ) / kSrcH );
	for( size_t i = 0; i < kCorners.size(); ++i )
	{
		const Dot c    = dotCentre( kCorners[ i ], kSrcW, kSrcH, kSide );
		const Vec3 S   = paneScreenPoint( w, c.u, c.v );
		const Vec3 img3 = mirror( w.sheets[ 0 ], S );
		double x, y;
		if( !project( w, img3, x, y ) )
			continue;
		//Visible only if the ray to the mirror image meets the pane and comes
		//back down onto this very point of the screen.
		const PaneHit h = paneRay( w, rig::normalize( img3 - w.eye ) );
		if( !h.onScreen || std::fabs( h.u - c.u ) > 1e-6 || std::fabs( h.v - c.v ) > 1e-6 )
			continue;
		//The dot's corners, projected: its size, and how far the projective
		//map moves the centroid off the projected centre.
		double cx = 0, cy = 0, extent = 0;
		const double hu = 0.5 * kSide / kSrcW, hv = 0.5 * kSide / kSrcH;
		const double du[ 4 ] = { -hu, hu, -hu, hu }, dv[ 4 ] = { -hv, -hv, hv, hv };
		for( int k = 0; k < 4; ++k )
		{
			double ex, ey;
			project( w, mirror( w.sheets[ 0 ], paneScreenPoint( w, c.u + du[ k ], c.v + dv[ k ] ) ), ex, ey );
			cx += 0.25 * ex;
			cy += 0.25 * ey;
			extent = std::max( extent, std::hypot( ex - x, ey - y ) );
		}
		if( x - extent < 2 || y - extent < 2 || x + extent > W - 2 || y + extent > H - 2 )
			continue;
		double mass      = 0;
		fit.visible[ i ] = true;
		fit.found[ i ]   = centroid( img, W, H, x, y, extent + 3.0, 0.0, fit.gx[ i ], fit.gy[ i ], mass );
		fit.px[ i ]      = x;
		fit.py[ i ]      = y;
		//Euler-Maclaurin bounds a sampled trapezoid's centroid within 1/8 px
		//here; three times that, plus twice the projective shift.
		fit.tol[ i ] = 0.375 + 2.0 * std::hypot( cx - x, cy - y );
	}
	return fit;
}

void geometryCheck( int W, int H, int fault, const std::vector< View >& views )
{
	for( const View& v : views )
	{
		const DotFit f = fitDots( W, H, fault, v );
		int seen = 0, wrong = 0;
		double worst = 0.0;
		for( int i = 0; i < 5; ++i )
		{
			if( !f.visible[ i ] )
				continue;
			++seen;
			//A dot the mirror puts in view and the picture does not show is
			//as wrong as one in the wrong place.
			const double e = f.found[ i ] ? std::hypot( f.gx[ i ] - f.px[ i ], f.gy[ i ] - f.py[ i ] ) : 1e9;
			if( f.found[ i ] )
				worst = std::max( worst, e / f.tol[ i ] );
			if( e > f.tol[ i ] )
				++wrong;
		}
		const std::string mount = v.mount == MountKind::Above ? "screen above, " : "";
		Check( seen >= 4 && wrong == 0,
		       "  " + mount + fmt( "sheet %.0f, elevation %.0f, azimuth %.0f: ", v.angle, v.elevation, v.azimuth )
		           + fmt( "%.0f of the %.0f dots in view where the mirror puts them (worst found %.2f of its tolerance)", seen - wrong, seen, worst ) );
		if( f.found[ 0 ] && f.found[ 1 ] && f.found[ 2 ] )
			Check( signedArea( f.gx[ 0 ], f.gy[ 0 ], f.gx[ 1 ], f.gy[ 1 ], f.gx[ 2 ], f.gy[ 2 ] ) > 0.0 && f.gy[ 2 ] > f.gy[ 0 ],
			       "    and the ghost reads the right way round and stands up: not mirrored, not inverted" );
		if( v.elevation == 0.0 && v.azimuth == 0.0 && f.found[ 0 ] && f.found[ 1 ] && f.found[ 2 ] && f.found[ 3 ] )
		{
			const double top = f.gx[ 3 ] - f.gx[ 2 ], bottom = f.gx[ 1 ] - f.gx[ 0 ];
			const double ptop = f.px[ 3 ] - f.px[ 2 ], pbottom = f.px[ 1 ] - f.px[ 0 ];
			const double ratio = top / bottom, want = ptop / pbottom;
			const double tol   = ( f.tol[ 2 ] + f.tol[ 3 ] ) / std::fabs( bottom ) + ( f.tol[ 0 ] + f.tol[ 1 ] ) * std::fabs( top ) / ( bottom * bottom );
			if( v.angle == 45.0 )
				Check( std::fabs( ratio - 1.0 ) <= tol && std::fabs( f.gx[ 0 ] - f.gx[ 2 ] ) <= f.tol[ 0 ] + f.tol[ 2 ]
				           && std::fabs( f.gy[ 2 ] - f.gy[ 3 ] ) <= f.tol[ 2 ] + f.tol[ 3 ],
				       fmt( "    at 45 degrees from a level seat the corners make a rectangle (top/bottom %.4f, tolerance %.4f)", ratio, tol ) );
			else
				Check( std::fabs( ratio - want ) <= tol && std::fabs( want - 1.0 ) > 3.0 * tol,
				       fmt( "    the keystone: top/bottom %.4f, predicted %.4f (tolerance %.4f)", ratio, want, tol ) );
		}
	}
}

int runGeometry()
{
	std::printf( "a dot on the hidden screen appears where the pane's mirror image of it is, projected\n" );
	const std::vector< View > views = { { 45, 0, 0 },
		                                { 40, 0, 0 },
		                                { 50, 0, 0 },
		                                { 45, 15, 0 },
		                                { 45, 0, 25 },
		                                { 55, 10, -20 },
		                                { 45, 0, 0, MountKind::Above },
		                                { 40, 0, 0, MountKind::Above },
		                                { 50, -10, 20, MountKind::Above } };
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		geometryCheck( r[ 0 ], r[ 1 ], kFaultNone, views );
		const int fixed    = failuresOf( [ & ] { geometryCheck( r[ 0 ], r[ 1 ], kFaultFixed45, { { 40, 0, 0 }, { 50, 0, 0 } } ); } );
		const int mirrored = failuresOf( [ & ] { geometryCheck( r[ 0 ], r[ 1 ], kFaultMirrored, { { 45, 0, 0 } } ); } );
		const int asBelow  = failuresOf( [ & ] { geometryCheck( r[ 0 ], r[ 1 ], kFaultAboveAsBelow, { { 45, 0, 0, MountKind::Above } } ); } );
		Negative( fixed > 0, fmt( "the reflection about a 45-degree pane whatever Sheet Angle says fails %.0f assertion(s)", fixed ) );
		Negative( mirrored > 0, fmt( "the screen's picture mirrored left to right fails %.0f assertion(s)", mirrored ) );
		Negative( asBelow > 0, fmt( "the screen overhead showing the floor's picture fails %.0f assertion(s)", asBelow ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --ripple
//---------------------------------------------------------------------------
/// The pane frame's membrane mode frequencies, from Rig.h's statement of
/// its size and the textbook f_mn ~ sqrt( (m/W)^2 + (n/L)^2 ).
std::vector< double > modeFrequencies( double f0, double A, double angle )
{
	const double Wf = A + 2.0, Lf = 1.5 / std::cos( angle );
	auto g          = [ & ]( int m, int n ) { return std::sqrt( ( m / Wf ) * ( m / Wf ) + ( n / Lf ) * ( n / Lf ) ); };
	std::vector< double > f;
	for( int k = 0; k < rig::kModeCount; ++k )
		f.push_back( f0 * g( rig::kModeM[ k ], rig::kModeN[ k ] ) / g( 1, 1 ) );
	return f;
}

void rippleCheck( int W, int H, int fault )
{
	constexpr int kFrames = 256;
	constexpr double kRate = 8.0;//frames a second
	constexpr int kSrcW = 640, kSrcH = 360, kSide = 12;
	MixRig rig;
	if( !rig.Init( W, H, InputSpec::Exact( W, H ), InputSpec::Exact( kSrcW, kSrcH ), true, fault ) )
		return;
	physics( rig );
	rig.Set( "Ripple", 1.0f );
	rig.Set( "Ripple Speed", ParamForRippleHz( 1.0 ) );
	const std::vector< Dot > srcDot = { { 0.37, 0.41 } };
	const int destSide              = std::max( 6, H / 30 );
	const Asked a                   = asked( rig.plugin );
	const World w                   = worldFor( a, W, H, static_cast< double >( kSrcW ) / kSrcH );
	const Dot c                     = dotCentre( srcDot[ 0 ], kSrcW, kSrcH, kSide );
	double gx0, gy0;
	project( w, mirror( w.sheets[ 0 ], paneScreenPoint( w, c.u, c.v ) ), gx0, gy0 );
	//The Dest marker just right of the ghost's window, so one small scissor
	//box holds both windows (below).
	const double ghostR   = 0.08 * H;
	const double markerR  = destSide + 3.0;
	const double markerX  = gx0 + ghostR + markerR + 4.0;
	const std::vector< Dot > destDot = { { markerX / W, gy0 / H } };
	rig.UploadSrc( dotsCard( kSrcW, kSrcH, srcDot, kSide ) );
	rig.UploadDest( dotsCard( W, H, destDot, destSide ) );
	const Dot dc = dotCentre( destDot[ 0 ], W, H, destSide );

	//Only the two windows are measured, so only they are shaded: the
	//scissor test leaves every fragment inside them exactly as it was and
	//saves the software renderer the other 97 % of 256 frames. The plugin
	//does not touch the scissor state; a host would not set it.
	const int x0 = std::max( 0, static_cast< int >( std::floor( gx0 - ghostR ) ) - 2 );
	const int x1 = std::min( W, static_cast< int >( std::ceil( dc.u * W + markerR ) ) + 2 );
	const int y0 = std::max( 0, static_cast< int >( std::floor( gy0 - std::max( ghostR, markerR ) ) ) - 2 );
	const int y1 = std::min( H, static_cast< int >( std::ceil( gy0 + std::max( ghostR, markerR ) ) ) + 2 );
	Check( dc.u * W + markerR + 2.0 < W, "  the marker and the ghost's window both fit the picture" );
	glScissor( x0, y0, x1 - x0, y1 - y0 );
	glEnable( GL_SCISSOR_TEST );

	//One frame every 1/8 s for 32 s: the ghost dot's track, and the Dest
	//marker's. The marker's centroid can move only as T varies across it,
	//which is smooth and a fraction of a percent: far under 0.01 px.
	std::vector< double > xs( kFrames ), ys( kFrames );
	double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9, destMove = 0.0, dx0 = 0.0, dy0 = 0.0;
	for( int f = 0; f < kFrames; ++f )
	{
		rig.seconds = f / kRate;
		rig.Render();
		const ImageF img = rig.PixelsF();
		double gx, gy, mass, dx, dy, dmass;
		centroid( img, W, H, gx0, gy0, ghostR, 0.0, gx, gy, mass );
		centroid( img, W, H, dc.u * W, dc.v * H, markerR, 0.0, dx, dy, dmass );
		if( f == 0 )
		{
			dx0 = dx;
			dy0 = dy;
		}
		destMove = std::max( destMove, std::hypot( dx - dx0, dy - dy0 ) );
		xs[ f ]  = gx;
		ys[ f ]  = gy;
		minX     = std::min( minX, gx );
		maxX     = std::max( maxX, gx );
		minY     = std::min( minY, gy );
		maxY     = std::max( maxY, gy );
	}
	glDisable( GL_SCISSOR_TEST );
	const double ghostRange = std::max( maxX - minX, maxY - minY );
	Check( destMove <= 0.01, fmt( "  a Dest marker seen through the rippling film does not move (%.4f px, tolerance 0.01)", destMove ) );
	Check( ghostRange >= 0.5, fmt( "  while the ghost of a dot does (%.2f px)", ghostRange ) );

	//The spectrum of the dot's track, Hann-windowed.
	double mx = 0, my = 0;
	for( int f = 0; f < kFrames; ++f )
	{
		mx += xs[ f ] / kFrames;
		my += ys[ f ] / kFrames;
	}
	const int bins = kFrames / 2;
	std::vector< double > power( bins + 1, 0.0 );
	for( int b = 0; b <= bins; ++b )
	{
		double xr = 0, xi = 0, yr = 0, yi = 0;
		for( int f = 0; f < kFrames; ++f )
		{
			const double hann = 0.5 - 0.5 * std::cos( 2.0 * kPi * f / kFrames );
			const double ph   = -2.0 * kPi * b * f / kFrames;
			xr += hann * ( xs[ f ] - mx ) * std::cos( ph );
			xi += hann * ( xs[ f ] - mx ) * std::sin( ph );
			yr += hann * ( ys[ f ] - my ) * std::cos( ph );
			yi += hann * ( ys[ f ] - my ) * std::sin( ph );
		}
		power[ b ] = xr * xr + xi * xi + yr * yr + yi * yi;
	}
	const double binHz            = kRate / kFrames;
	const std::vector< double > fk = modeFrequencies( a.rippleHz, w.A, a.angle );
	double top                    = 0.0;
	int topBin                    = 0;
	for( int b = 1; b <= bins; ++b )
		if( power[ b ] > top )
		{
			top    = power[ b ];
			topBin = b;
		}
	auto nearMode = [ & ]( double b ) {
		for( double f : fk )
			if( std::fabs( b - f / binHz ) <= 1.5 )
				return true;
		return false;
	};
	int found = 0;
	std::string list;
	for( double f : fk )
	{
		const int centre = static_cast< int >( std::lround( f / binHz ) );
		bool peak        = false;
		for( int b = std::max( 1, centre - 1 ); b <= std::min( bins - 1, centre + 1 ); ++b )
			if( power[ b ] >= power[ b - 1 ] && power[ b ] >= power[ b + 1 ] && power[ b ] >= 0.005 * top )
				peak = true;
		found += peak ? 1 : 0;
		list += fmt( peak ? " %.3f" : " (%.3f)", f );
	}
	int stray = 0;
	for( int b = 2; b < bins; ++b )
		if( power[ b ] >= power[ b - 1 ] && power[ b ] >= power[ b + 1 ] && power[ b ] >= 0.05 * top && !nearMode( b ) )
			++stray;
	Check( found >= 4 && nearMode( topBin ),
	       fmt( "  the track's spectrum peaks at %.0f of the frame's six mode frequencies, Hz:", found ) + list
	           + fmt( " (strongest at %.3f Hz)", topBin * binHz ) );
	Check( stray == 0, fmt( "  and nowhere else above 5%% of the strongest (%.0f stray peaks)", stray ) );
}

int runRipple()
{
	std::printf( "the foil ripples as a membrane in its frame: the ghost wobbles at the modes' frequencies, the stage does not\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		rippleCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int caught = failuresOf( [ & ] { rippleCheck( r[ 0 ], r[ 1 ], kFaultModesLocked ); } );
		Negative( caught > 0, fmt( "every mode at the fundamental's frequency fails %.0f assertion(s)", caught ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --opacity
//---------------------------------------------------------------------------
/// Apple's software renderer's float noise between two plugin instances'
/// pictures (pgtest --opacity, below): the stated float budget, kLightBound,
/// 2.3e-5 -- 130 times the worst measured, and a hundredth of a byte.
constexpr double kSoftwareFloatNoise = kLightBound;

void opacityCheck( int W, int H, int fault )
{
	//Opacity 0 is the black-Src picture, to the bit: the glass stays.
	Image atZero, blackSrc;
	ImageF atZeroF, blackSrcF;
	for( int pass = 0; pass < 2; ++pass )
	{
		for( int fl = 0; fl < 2; ++fl )
		{
			MixRig rig;
			if( !rig.Init( W, H, fl == 1, fault ) )
				return;
			rig.UploadDest( videoCard( W, H ) );
			rig.UploadSrc( pass == 0 ? figureCard( W, H ) : flatField( W, H, kBlack ) );
			rig.Set( "Opacity", pass == 0 ? 0.0f : 1.0f );
			rig.seconds = 1.25;//the shipped ripple, mid-swing
			rig.Render();
			if( fl == 0 )
				( pass == 0 ? atZero : blackSrc ) = rig.Pixels();
			else
				( pass == 0 ? atZeroF : blackSrcF ) = rig.PixelsF();
		}
	}
	int floatDiffer   = 0;
	double worstFloat = 0.0;
	for( size_t i = 0; i < atZeroF.size(); ++i )
		if( std::memcmp( &atZeroF[ i ], &blackSrcF[ i ], 4 ) != 0 )
		{
			++floatDiffer;
			worstFloat = std::max( worstFloat, static_cast< double >( std::fabs( atZeroF[ i ] - blackSrcF[ i ] ) ) );
		}
	//Apple's software renderer is not bit-identical from one plugin instance
	//to another: at 640x360 it left 239 to 1,425 floats of the two pictures
	//apart, a different count each run (v0.1.0's plugin too), worst 1.79e-7
	//(about three float ulps at 1), and never a byte; at 320x180, none
	//(measured 2026-12-05, M4 Max). There the floats are held to
	//kSoftwareFloatNoise; on a GPU, to the bit, and the bytes always.
	const char* renderer   = std::getenv( "PGTEST_RENDERER" );
	const bool software    = renderer != nullptr && std::strcmp( renderer, "software" ) == 0;
	const double floatTol  = software ? kSoftwareFloatNoise : 0.0;
	Check( differingBytes( atZero, blackSrc ) == 0 && worstFloat <= floatTol,
	       fmt( "  Opacity 0 is the black-Src picture: to the bit in 8 bits (%.0f bytes differ), floats within %.0e (%.0f differ, worst %.3g): the glass stays",
	            differingBytes( atZero, blackSrc ), floatTol, floatDiffer, worstFloat ) );

	//The ghost's light is linear in Opacity.
	MixRig rig;
	if( !rig.Init( W, H, true, fault ) )
		return;
	rig.Set( "Ripple", 0.0f );
	rig.UploadDest( flatField( W, H, kBlack ) );
	rig.UploadSrc( figureCard( W, H ) );
	rig.Set( "Opacity", 1.0f );
	rig.Render();
	const ImageF full = rig.PixelsF();
	double worst      = 0.0;
	long n            = 0;
	for( float o : { 0.25f, 0.5f, 0.75f } )
	{
		rig.Set( "Opacity", o );
		rig.Render();
		const ImageF part = rig.PixelsF();
		for( size_t i = 0; i < part.size(); i += 4 )
			for( int c = 0; c < 3; ++c )
			{
				const double L1 = decodeSrgb( full[ i + c ] );
				if( L1 >= 0.999 )
					continue;
				worst = std::max( worst, std::fabs( decodeSrgb( part[ i + c ] ) - o * L1 ) );
				++n;
			}
	}
	Check( worst <= kLightTol, fmt( "  the ghost's light is Opacity times its light at 1, in linear light (%.0f samples, worst %.2g, tolerance %.0e)", n, worst, kLightTol ) );
}

int runOpacity()
{
	std::printf( "Opacity is the source's light: the ghost scales with it, and at 0 the glass is still there\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		opacityCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int caught = failuresOf( [ & ] { opacityCheck( r[ 0 ], r[ 1 ], kFaultCrossfade ); } );
		Negative( caught > 0, fmt( "Opacity as a crossfade to the bare stage fails %.0f assertion(s)", caught ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --pyramid
//---------------------------------------------------------------------------
/// The first sheet a ray meets, or -1.
int firstSheet( const World& w, Vec3 o, Vec3 d, double& t )
{
	int best = -1;
	t        = 1e30;
	for( size_t j = 0; j < w.sheets.size(); ++j )
	{
		double tj;
		if( hitSheet( w.sheets[ j ], o, d, tj ) && tj < t )
		{
			t    = tj;
			best = static_cast< int >( j );
		}
	}
	return best;
}

/// The clip's upper part. From a level seat with four sides the FAR arm of
/// the feed is seen directly through the pyramid, squashed, across the
/// lower part of the near face's ghost (AGENTS.md) -- real, and in the way
/// of a measurement, so the dots stay above it.
const std::vector< Dot > kHighTriangle = { { 0.28, 0.62 }, { 0.72, 0.66 }, { 0.40, 0.90 } };
/// Apex up the room is the same upside down: the far arm crosses the upper
/// part of the near face's ghost, and the dots stay below it.
const std::vector< Dot > kLowTriangle = { { 0.28, 0.10 }, { 0.72, 0.14 }, { 0.40, 0.38 } };

struct PyramidDots
{
	int seen = 0, wrong = 0;
	double worst = 0.0;
	bool orientationOk = true;
	int orientations   = 0;
};

/// The dots of kTriangle in the feed, measured from one view: through face
/// `face`'s reflection (direct = false) or straight down onto the screen.
/// `fromFeed`, if given, replaces the formula's picture points with ones
/// SW Pepper Feed was MEASURED to draw (key 3 j + i, in units of the feed's
/// short side, `feedPixel` of them to a feed pixel): the two plugins'
/// layouts compared in the picture.
using FeedPoints = std::map< int, std::pair< double, double > >;

PyramidDots pyramidDots( int W, int H, int fault, int sides, double azimuthDeg, double elevationDeg, bool direct,
                         const FeedPoints* fromFeed = nullptr, double feedPixel = 0.0, const Image* clip = nullptr, int clipW = 640, int clipH = 360,
                         MountKind mount = MountKind::Below )
{
	PyramidDots r;
	constexpr int kSide = 32;
	MixRig rig;
	if( !rig.Init( W, H, InputSpec::Exact( W, H ), InputSpec::Exact( clipW, clipH ), true, fault ) )
		return r;
	physics( rig );
	rig.Set( "Rig", 1.0f );
	rig.Set( "Sides", sides == 4 ? 0.0f : 1.0f );
	rig.Set( "Screen", 0.0f );
	rig.Set( "Sheet", static_cast< float >( SheetKind::Acrylic ) );
	rig.Set( "Elevation", ParamForElevation( elevationDeg * kDegree ) );
	rig.Set( "Azimuth", ParamForAzimuth( azimuthDeg * kDegree ) );
	rig.Set( "Mount", static_cast< float >( mount ) );
	rig.UploadDest( flatField( W, H, kBlack ) );
	const int side                  = clip ? std::max( 4, clipW / 24 ) : kSide;
	const std::vector< Dot >& spots = clip ? kTriangle : ( mount == MountKind::Above ? kLowTriangle : kHighTriangle );
	rig.UploadSrc( clip ? *clip : dotsCard( clipW, clipH, spots, side ) );
	rig.Render();
	const ImageF img = rig.PixelsF();
	const World w    = worldFor( asked( rig.plugin ), W, H, static_cast< double >( clipW ) / clipH );
	const int face   = static_cast< int >( std::lround( azimuthDeg / ( 360.0 / sides ) ) + sides ) % sides;
	for( int j = 0; j < sides; ++j )
	{
		if( !direct && j != face )
			continue;
		double gx[ 3 ], gy[ 3 ];
		bool all = true;
		for( int i = 0; i < 3; ++i )
		{
			const Dot c  = dotCentre( spots[ i ], clipW, clipH, side );
			const int k  = direct ? j : armUnder( w, j );
			double fx, fy;
			feedPointFor( w, k, c.u, c.v, fx, fy );
			if( fromFeed )
			{
				const auto found = fromFeed->find( 3 * k + i );
				if( found == fromFeed->end() )
				{
					all = false;
					continue;
				}
				fx = found->second.first;
				fy = found->second.second;
			}
			const Vec3 S = pyramidScreenPoint( w, fx, fy );
			const Vec3 X = direct ? S : mirror( w.sheets[ j ], S );
			double x, y;
			if( !project( w, X, x, y ) )
			{
				all = false;
				continue;
			}
			if( !direct )
			{
				//Seen only if the ray to the image meets this face first.
				double t;
				const Vec3 d = rig::normalize( X - w.eye );
				if( firstSheet( w, w.eye, d, t ) != j || t > std::sqrt( rig::dot( X - w.eye, X - w.eye ) ) )
				{
					all = false;
					continue;
				}
			}
			//The dot's extent and its projective shift, as in --geometry.
			const double hu = 0.5 * side / clipW, hv = 0.5 * side / clipH;
			double cx = 0, cy = 0, extent = 0;
			const double du[ 4 ] = { -hu, hu, -hu, hu }, dv[ 4 ] = { -hv, -hv, hv, hv };
			for( int k = 0; k < 4; ++k )
			{
				double ex, ey, qx, qy;
				feedPointFor( w, direct ? j : armUnder( w, j ), c.u + du[ k ], c.v + dv[ k ], qx, qy );
				const Vec3 Q = pyramidScreenPoint( w, qx, qy );
				project( w, direct ? Q : mirror( w.sheets[ j ], Q ), ex, ey );
				cx += 0.25 * ex;
				cy += 0.25 * ey;
				extent = std::max( extent, std::hypot( ex - x, ey - y ) );
			}
			if( x - extent < 2 || y - extent < 2 || x + extent > W - 2 || y + extent > H - 2 )
			{
				all = false;
				continue;
			}
			double mass;
			//Straight down, the screen is bright and the faces' own
			//reflections of it faint: count only what is over a third.
			if( !centroid( img, W, H, x, y, extent + 2.0, direct ? 0.3 : 0.0, gx[ i ], gy[ i ], mass ) )
			{
				all = false;
				continue;
			}
			double tol = 0.375 + 2.0 * std::hypot( cx - x, cy - y );
			if( fromFeed )
			{
				//The feed's own measurement error, 0.375 of its pixels, seen here.
				double ex, ey;
				project( w, pyramidScreenPoint( w, fx + feedPixel, fy ), ex, ey );
				tol += 0.375 * std::hypot( ex - x, ey - y );
			}
			const double e = std::hypot( gx[ i ] - x, gy[ i ] - y );
			++r.seen;
			r.worst = std::max( r.worst, e / tol );
			if( e > tol )
				++r.wrong;
		}
		if( all )
		{
			++r.orientations;
			//Through a face, the right way round (as the clip); straight
			//down, the arm itself, which is the clip mirrored.
			const double area = signedArea( gx[ 0 ], gy[ 0 ], gx[ 1 ], gy[ 1 ], gx[ 2 ], gy[ 2 ] );
			if( direct ? area >= 0.0 : area <= 0.0 )
				r.orientationOk = false;
		}
	}
	return r;
}

void pyramidCheck( int W, int H, int fault, bool belowToo = true )
{
	const struct
	{
		int sides;
		MountKind mount;
		std::vector< double > azimuths;
		double elevation;
	} cases[] = { { 4, MountKind::Below, { 0, 90, 180, -90 }, 0.0 },
		          { 3, MountKind::Below, { 0, 120, -120 }, 0.0 },
		          { 4, MountKind::Above, { 0, 90, 180, -90 }, 0.0 },
		          { 3, MountKind::Above, { 0, 120, -120 }, 0.0 },
		          { 4, MountKind::Above, { 0, 45 }, 10.0 } };
	for( const auto& c : cases )
	{
		if( !belowToo && c.mount == MountKind::Below )
			continue;
		for( double az : c.azimuths )
		{
			const PyramidDots d = pyramidDots( W, H, fault, c.sides, az, c.elevation, false, nullptr, 0.0, nullptr, 640, 360, c.mount );
			Check( d.seen == 3 && d.wrong == 0 && d.orientations == 1 && d.orientationOk,
			       std::string( c.mount == MountKind::Above ? "  apex up under the screen, " : "  " )
			           + fmt( "%.0f sides, from azimuth %.0f, elevation %.0f: the near face shows the clip the right way round, ", c.sides, az, c.elevation )
			           + fmt( "%.0f of 3 dots where its mirror puts them (worst found %.2f of tolerance)", d.seen - d.wrong, d.worst ) );
		}
	}
	if( !belowToo )
		return;
	const PyramidDots top = pyramidDots( W, H, fault, 4, 0.0, 60.0, true );
	Check( top.seen >= 8 && top.wrong == 0 && top.orientations >= 2 && top.orientationOk,
	       fmt( "  from 60 degrees up the screen is seen directly: %.0f dots of %.0f arms where they are, each arm mirrored (worst found %.2f of tolerance)",
	            top.seen - top.wrong, top.orientations, top.worst ) );
}

int runPyramid()
{
	std::printf( "the pyramid: each face reflects its arm of the feed, which reads the right way round\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		pyramidCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int caught  = failuresOf( [ & ] { pyramidCheck( r[ 0 ], r[ 1 ], kFaultRotatedArms ); } );
		const int asBelow = failuresOf( [ & ] { pyramidCheck( r[ 0 ], r[ 1 ], kFaultAboveAsBelow, false ); } );
		Negative( caught > 0, fmt( "the arms as rotated copies, not reflections, fails %.0f assertion(s)", caught ) );
		Negative( asBelow > 0, fmt( "apex up with the feed and picture laid out for apex down fails %.0f assertion(s)", asBelow ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --feed
//---------------------------------------------------------------------------
void feedCheck( int W, int H, int fault )
{
	//The clip at about the arm's own scale, so its minification is mild.
	const int inW = W / 4, inH = H / 4;
	const int side = std::max( 4, inW / 24 );
	const Image clip = dotsCard( inW, inH, kTriangle, side );
	for( MountKind mount : { MountKind::Below, MountKind::Above } )
	for( int sides : { 4, 3 } )
	{
		FeedRig rig;
		if( !rig.Init( W, H, InputSpec::Exact( inW, inH ), true, fault ) )
			return;
		rig.Set( "Sides", sides == 4 ? 0.0f : 1.0f );
		rig.Set( "Mount", static_cast< float >( mount ) );
		const bool above = mount == MountKind::Above;
		rig.Upload( clip );
		rig.Render();
		const ImageF img = rig.out.PixelsF();
		rig.Render();
		const Image bytes = rig.out.Pixels();
		const double S    = std::min( W, H );
		const double A    = static_cast< double >( inW ) / inH;
		const double c    = CentreFromParam( rig.plugin.GetFloatParameter( Feed::PT_CENTRE ) );
		const double r0   = 0.5 * c;
		const double armW = std::min( c * std::tan( kPi / sides ), A * ( 0.5 - r0 ) ), armD = armW / A;

		int seen = 0, wrong = 0, mirrored = 0;
		double worst = 0.0;
		FeedPoints measured;
		for( int j = 0; j < sides; ++j )
		{
			double gx[ 3 ] = {}, gy[ 3 ] = {};
			int found      = 0;
			for( int i = 0; i < 3; ++i )
			{
				const Dot d = dotCentre( kTriangle[ i ], inW, inH, side );
				double fx, fy;
				//Apex up, each arm holds the clip a half turn round: top inward.
				feedPoint( sides, r0, armW, armD, j, above ? 1.0 - d.u : d.u, above ? 1.0 - d.v : d.v, fx, fy );
				const double x = fx * S + 0.5 * W, y = fy * S + 0.5 * H;
				double mass;
				//Half the dot, in the arm's pixels, and some.
				const double extent = 0.75 * side * armW * S / inW + 2.0;
				if( !centroid( img, W, H, x, y, extent, 0.0, gx[ i ], gy[ i ], mass ) )
					continue;
				measured[ 3 * j + i ] = { ( gx[ i ] - 0.5 * W ) / S, ( gy[ i ] - 0.5 * H ) / S };
				++seen;
				++found;
				const double e = std::hypot( gx[ i ] - x, gy[ i ] - y );
				worst          = std::max( worst, e );
				if( e > 0.375 )
					++wrong;
			}
			if( found == 3 && signedArea( gx[ 0 ], gy[ 0 ], gx[ 1 ], gy[ 1 ], gx[ 2 ], gy[ 2 ] ) < 0.0 )
				++mirrored;
		}
		const std::string who = std::string( above ? "  screen above (top inward), " : "  " ) + fmt( "%.0f sides", sides );
		Check( seen == 3 * sides && wrong == 0,
		       who + fmt( ": %.0f of %.0f dots where its arm puts them (worst found %.3f px, tolerance 0.375)", seen - wrong, 3.0 * sides, worst ) );
		Check( mirrored == sides, who + fmt( ": every arm holds the clip MIRRORED, determinant -1 (%.0f of %.0f)", mirrored, sides ) );

		//Outside the arms: exactly black. Everywhere: opaque.
		int lit = 0, translucent = 0;
		for( int y = 0; y < H; ++y )
			for( int x = 0; x < W; ++x )
			{
				const size_t at = ( static_cast< size_t >( y ) * W + x ) * 4;
				if( bytes[ at + 3 ] != 255 )
					++translucent;
				const double px = ( x + 0.5 - 0.5 * W ) / S, py = ( y + 0.5 - 0.5 * H ) / S;
				bool inside     = false;
				for( int j = 0; j < sides && !inside; ++j )
				{
					const double theta = 2.0 * kPi * j / sides;
					const double ax = std::sin( theta ), ay = -std::cos( theta );
					const double r = px * ax + py * ay - r0, e = px * -ay + py * ax;
					inside         = r >= -1e-4 && r <= armD + 1e-4 && std::fabs( e ) <= 0.5 * armW + 1e-4;
				}
				if( !inside && ( bytes[ at ] || bytes[ at + 1 ] || bytes[ at + 2 ] ) )
					++lit;
			}
		Check( lit == 0 && translucent == 0, who + fmt( ": outside the arms exactly black (%.0f lit), alpha 255 everywhere (%.0f not)", lit, translucent ) );

		//The simulator looks into the same layout: from 60 degrees up, SW
		//Pepper's pyramid screen shows each dot where the FEED was measured
		//to put it -- the two plugins compared, not each against a formula.
		if( sides == 4 && !above )
		{
			const PyramidDots top = pyramidDots( W, H, fault, 4, 0.0, 60.0, true, &measured, 1.0 / S, &clip, inW, inH );
			Check( top.seen >= 8 && top.wrong == 0,
			       fmt( "  SW Pepper's pyramid screen shows the feed's own dots where the feed drew them (%.0f seen from 60 degrees up, worst %.2f of tolerance)", top.seen, top.worst ) );
		}
		//Overhead the screen faces away from any seat: compared instead in
		//the near face, which must show the feed's dots where its mirror
		//puts the ones the feed drew, the right way round.
		if( sides == 4 && above )
		{
			const PyramidDots face = pyramidDots( W, H, fault, 4, 0.0, 10.0, false, &measured, 1.0 / S, &clip, inW, inH, MountKind::Above );
			Check( face.seen == 3 && face.wrong == 0 && face.orientationOk,
			       fmt( "  apex up, SW Pepper's near face shows the feed's own dots where its mirror puts them, the right way round (%.0f seen, worst %.2f of tolerance)", face.seen,
			            face.worst ) );
		}
	}
}

int runFeed()
{
	std::printf( "SW Pepper Feed: the clip in each arm, top outward (screen above: inward), as a mirror image, over black\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		feedCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int caught  = failuresOf( [ & ] { feedCheck( r[ 0 ], r[ 1 ], kFaultRotatedArms ); } );
		const int asBelow = failuresOf( [ & ] { feedCheck( r[ 0 ], r[ 1 ], kFaultAboveAsBelow ); } );
		Negative( caught > 0, fmt( "rotated arms, the common layout, fails %.0f assertion(s)", caught ) );
		Negative( asBelow > 0, fmt( "the screen-above feed laid out top outward, as for apex down, fails %.0f assertion(s)", asBelow ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --mutation
//---------------------------------------------------------------------------
int runMutation()
{
	std::printf( "one character of the shipped fragment shader fails a check\n\n" );
	const std::string shipped = AssembleFragment( kPepperFragment );
	const std::string from    = "vec3 tau  = pow( Tint, 1.0 / max( cost, vec3( 1e-4 ) ) );";
	const std::string to      = "vec3 tau  = pow( Tint, 1.0 * max( cost, vec3( 1e-4 ) ) );";
	const size_t at           = shipped.find( from );
	Check( at != std::string::npos && shipped.find( from, at + 1 ) == std::string::npos, "the line to mutate occurs exactly once in the shipped shader" );
	if( at == std::string::npos )
		return 1;
	std::string mutated = shipped;
	mutated.replace( at, from.size(), to );
	int differ = 0;
	for( size_t i = 0; i < shipped.size(); ++i )
		if( shipped[ i ] != mutated[ i ] )
			++differ;
	Check( differ == 1, fmt( "the mutation is one character (%.0f differ): the tint over cos(t) of the path, not 1 / cos(t)", differ ) );

	Image defaultBytes, hookBytes;
	for( int pass = 0; pass < 2; ++pass )
	{
		MixRig rig;
		if( !rig.Init( 320, 180, false, kFaultNone, pass ? shipped.c_str() : nullptr ) )
			return 1;
		rig.UploadDest( stageCard( 320, 180 ) );
		rig.UploadSrc( figureCard( 320, 180 ) );
		rig.Set( "Thickness", 0.5f );
		rig.Set( "Tint_Blue", 0.7f );
		rig.seconds = 0.7;
		rig.Render();
		( pass ? hookBytes : defaultBytes ) = rig.Pixels();
	}
	Check( differingBytes( defaultBytes, hookBytes ) == 0, "the shipped text through the hook renders the default path's bytes" );

	const int shippedFails = failuresOf( [ & ] { doubleCheck( 320, 180, kFaultNone, shipped.c_str() ); } );
	Check( shippedFails == 0, "--double passes with the shipped text through the hook" );
	const int mutatedFails = failuresOf( [ & ] { doubleCheck( 320, 180, kFaultNone, mutated.c_str() ); } );
	Negative( mutatedFails > 0, fmt( "--double fails the mutated shader (%.0f assertion(s))", mutatedFails ) );
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --bench
//---------------------------------------------------------------------------
double benchAt( int width, int height, int frames, bool pyramid )
{
	MixRig rig;
	if( !rig.Init( width, height ) )
		return -1.0;
	rig.UploadDest( stageCard( width, height ) );
	rig.UploadSrc( figureCard( width, height ) );
	if( pyramid )
		rig.Set( "Rig", 1.0f );
	const int warmup = 5;
	for( int frame = 0; frame < warmup; ++frame )
	{
		rig.seconds = frame / 60.0;
		rig.Render();
	}
	glFinish();
	const auto start = std::chrono::steady_clock::now();
	for( int frame = 0; frame < frames; ++frame )
	{
		rig.seconds = ( warmup + frame ) / 60.0;
		rig.Render();
	}
	glFinish();
	const auto end = std::chrono::steady_clock::now();
	return std::chrono::duration< double >( end - start ).count() * 1000.0 / frames;
}

int runBench( int frames )
{
	struct Size
	{
		const char* name;
		int width, height;
	};
	const Size sizes[] = { { "1280x720 ", 1280, 720 }, { "1920x1080", 1920, 1080 }, { "3840x2160", 3840, 2160 } };
	std::printf( "%d frames each after a 5-frame warm-up, glFinish both sides; shipped defaults (a PET foil pane, rippling), then Rig = Pyramid.\n\n", frames );
	std::printf( "resolution     pane ms/frame   %% of 60fps   | pyramid ms/frame   %% of 60fps\n" );
	for( const Size& size : sizes )
	{
		const double pane = benchAt( size.width, size.height, frames, false );
		const double pyr  = benchAt( size.width, size.height, frames, true );
		if( pane < 0.0 || pyr < 0.0 )
			return 1;
		std::printf( "%s      %7.3f       %5.1f%%     |     %7.3f        %5.1f%%\n", size.name, pane, pane / 16.667 * 100.0, pyr, pyr / 16.667 * 100.0 );
	}
	return 0;
}

//---------------------------------------------------------------------------
// --alpha: Resolume hands every FFGL input premultiplied (a mixer's Dest
// measured in Arena 7.29 and 7.27.1; an effect's input; every clip), and a
// blend mode's output is the composite the layer above is handed as its own
// Dest, so it is premultiplied too. A keyed input must therefore give
// exactly what the same input composited over black gives, opaque; and the
// mixer's output must be valid premultiplied colour, no channel over alpha,
// alpha = max( Dest's alpha, the brightest channel ). The cards are keyed in
// four bands, alpha 0, 64, 128 and 255, in straight colours that differ, so
// a second multiplication by alpha shows in every band but the opaque one.
// The four repeat twice across the picture, so each lies under the ghost.
//---------------------------------------------------------------------------
Image keyedBands( int W, int H )
{
	static const unsigned char alphas[ 4 ] = { 0, 64, 128, 255 };
	static const Rgb colours[ 4 ]          = { { 0xE0, 0x60, 0x30 }, { 0x40, 0xD0, 0x90 }, { 0xF0, 0xC0, 0x20 }, { 0x30, 0x70, 0xE0 } };
	Image image( static_cast< size_t >( W ) * H * 4 );
	for( int y = 0; y < H; ++y )
		for( int x = 0; x < W; ++x )
		{
			const int band = ( ( x * 8 ) / W ) % 4;
			put( image, W, x, y, colours[ band ], alphas[ band ] );
		}
	return image;
}

/// The keyed card composited over black: its premultiplied bytes, opaque.
Image overBlack( const Image& keyed )
{
	Image out = premultiplied( keyed );
	for( size_t i = 3; i < out.size(); i += 4 )
		out[ i ] = 255;
	return out;
}

double worstDifference( const ImageF& a, const ImageF& b, bool rgbOnly )
{
	double worst = 0.0;
	for( size_t i = 0; i < a.size() && i < b.size(); ++i )
		if( !rgbOnly || i % 4 != 3 )
			worst = std::max( worst, static_cast< double >( std::fabs( a[ i ] - b[ i ] ) ) );
	return worst;
}

void alphaCheck( int W, int H, int fault )
{
	const Image keyed = keyedBands( W, H ), black = overBlack( keyed );

	//1. SW Pepper Feed: the arms show the clip over black.
	{
		ImageF pics[ 2 ];
		for( int k = 0; k < 2; ++k )
		{
			FeedRig rig;
			if( !rig.Init( W, H, InputSpec::Exact( W, H ), true, fault ) )
				return;
			rig.Upload( k == 0 ? keyed : black );
			rig.Render();
			pics[ k ] = rig.out.PixelsF();
		}
		const double worst = worstDifference( pics[ 0 ], pics[ 1 ], false );
		Check( worst <= kLightTol, fmt( "  SW Pepper Feed: a keyed clip gives what the clip over black gives (worst %.3g, tolerance %.0e)", worst, kLightTol ) );
	}

	auto mix = [ & ]( const Image& dest, const Image& src, ImageF& out ) {
		MixRig rig;
		if( !rig.Init( W, H, true, fault ) )
			return false;
		physics( rig );
		rig.UploadDest( dest );
		rig.UploadSrc( src );
		rig.Render();
		out = rig.PixelsF();
		return true;
	};

	//2. Src keyed: the screen shows the picture over black.
	{
		ImageF a, b;
		const Image stage = videoCard( W, H );
		Image opaqueStage = stage;
		for( size_t i = 3; i < opaqueStage.size(); i += 4 )
			opaqueStage[ i ] = 255;
		if( !mix( opaqueStage, keyed, a ) || !mix( opaqueStage, black, b ) )
			return;
		const double worst = worstDifference( a, b, false );
		Check( worst <= kLightTol, fmt( "  SW Pepper: a keyed screen (Src) gives what it gives over black (worst %.3g, tolerance %.0e)", worst, kLightTol ) );
	}

	//3. Dest keyed, under a bright opaque screen: the stage's colour as it
	//would be over black, the alpha the stage's or the ghost's, and valid
	//premultiplied colour everywhere -- where Dest is clear the ghost alone.
	{
		ImageF a, b;
		const Image screen = figureCard( W, H );
		if( !mix( keyed, screen, a ) || !mix( black, screen, b ) )
			return;
		const double worstRgb = worstDifference( a, b, true );
		const Image held      = premultiplied( keyed );
		double over = 0.0, worstAlpha = 0.0;
		long ghostOverClear = 0;
		for( size_t i = 0; i < a.size(); i += 4 )
		{
			const double r = a[ i ], g = a[ i + 1 ], bl = a[ i + 2 ], al = a[ i + 3 ];
			const double brightest = std::max( { r, g, bl } );
			over                   = std::max( over, brightest - al );
			worstAlpha             = std::max( worstAlpha, std::fabs( al - std::max( held[ i + 3 ] / 255.0, brightest ) ) );
			if( held[ i + 3 ] == 0 && brightest > 0.05 )
				++ghostOverClear;
		}
		Check( worstRgb <= kLightTol, fmt( "  SW Pepper: a keyed stage (Dest) gives, premultiplied, the colour the stage over black gives (worst %.3g, tolerance %.0e)", worstRgb, kLightTol ) );
		Check( over <= kLightTol, fmt( "  and the output is valid premultiplied colour: no channel over alpha (worst %.3g over, tolerance %.0e)", over, kLightTol ) );
		Check( worstAlpha <= kLightTol, fmt( "  and its alpha is max( Dest's alpha, the brightest channel ) (worst %.3g, tolerance %.0e)", worstAlpha, kLightTol ) );
		Check( ghostOverClear > 100, fmt( "  (a ghost over the clear band was seen: %.0f pixels)", ghostOverClear ) );
	}
}

int runAlpha()
{
	std::printf( "alpha: inputs premultiplied in, the mixer's output premultiplied out; a keyed input is the input over black\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		alphaCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int straight = failuresOf( [ & ] { alphaCheck( r[ 0 ], r[ 1 ], kFaultStraightAlpha ); } );
		Negative( straight > 0, fmt( "inputs multiplied by alpha again and the output straight (v0.1.0) fails %.0f assertion(s)", straight ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --handover: the clock as Resolume drives it. Milliseconds from
// kHostOriginMs, unit undeclared, 60 frames a second, the vote fed a
// synthetic wall clock that keeps pace; a fast ripple, so the foil's phase
// shows in the picture. Drawn once, the clock must settle on milliseconds
// and every frame must step by exactly 1/60 s, the frame it settles on
// included (the hand-over: it used to step across the wall clock and the
// host's, by ~88,000 s). Drawn three times per instant, each repeat 4 ms of
// wall time after the last as a preview is drawn after the output, every
// repeat must be the instant's first draw to the byte, and the run the
// once-drawn run, seconds and bytes.
//---------------------------------------------------------------------------
struct ClockRun
{
	std::vector< double > elapsed;
	std::vector< Image > pictures;
	int settledAt     = -1;
	double scale      = 0.0;
	long repeatsDiffer = 0;
};

ClockRun clockRun( int W, int H, int frames, int repeats, int fault )
{
	ClockRun run;
	MixRig rig;
	rig.hostMillis = true;
	if( !rig.Init( W, H, false, fault ) )
		return run;
	rig.Set( "Ripple", 1.0f );
	rig.Set( "Ripple Speed", 1.0f );
	rig.UploadDest( stageCard( W, H ) );
	rig.UploadSrc( figureCard( W, H ) );
	for( int k = 0; k < frames; ++k )
	{
		Image first;
		for( int r = 0; r < repeats; ++r )
		{
			rig.Draw( k / 60.0, r );
			const Image now = rig.Pixels();
			if( r == 0 )
			{
				first = now;
				run.elapsed.push_back( rig.plugin.ElapsedForTest() );
				run.pictures.push_back( now );
			}
			else
				run.repeatsDiffer += differingBytes( first, now );
		}
		if( run.settledAt < 0 && rig.plugin.ClockScaleForTest() != 0.0 )
			run.settledAt = k;
	}
	run.scale = rig.plugin.ClockScaleForTest();
	return run;
}

void handoverCheck( int W, int H, int fault )
{
	constexpr int kFrames = 24;
	const ClockRun once   = clockRun( W, H, kFrames, 1, fault );
	const ClockRun thrice = clockRun( W, H, kFrames, 3, fault );
	if( once.elapsed.size() != kFrames || thrice.elapsed.size() != kFrames )
	{
		Check( false, "the rig renders" );
		return;
	}
	Check( once.scale == 0.001 && once.settledAt >= 0,
	       fmt( "  the clock settles on milliseconds (scale %.4g, on frame %.0f of %.0f)", once.scale, once.settledAt, kFrames ) );
	double worstStep = 0.0;
	int worstAt      = 0;
	for( int k = 1; k < kFrames; ++k )
	{
		const double off = std::fabs( once.elapsed[ k ] - once.elapsed[ k - 1 ] - 1.0 / 60.0 );
		if( off > worstStep )
		{
			worstStep = off;
			worstAt   = k;
		}
	}
	Check( worstStep <= 1e-6, fmt( "  every frame steps by 1/60 s, the hand-over's too (worst %.3g s off, at frame %.0f; tolerance 1e-6)", worstStep, worstAt ) );

	Check( thrice.repeatsDiffer == 0, fmt( "  drawn three times, each repeat is the instant's first draw to the byte (%.0f bytes differ)", thrice.repeatsDiffer ) );
	//Two plugin instances: Apple's software renderer is not bit-identical
	//from one instance's draw to another's (a handful of floats, at most a
	//level; pgtest --opacity sees the same on v0.1.0), so the pictures are
	//held to one level and the seconds exactly.
	double worstSeconds = 0.0;
	int worstLevel      = 0;
	for( int k = 0; k < kFrames; ++k )
	{
		worstSeconds = std::max( worstSeconds, std::fabs( thrice.elapsed[ k ] - once.elapsed[ k ] ) );
		for( size_t i = 0; i < once.pictures[ k ].size() && i < thrice.pictures[ k ].size(); ++i )
			worstLevel = std::max( worstLevel, std::abs( static_cast< int >( thrice.pictures[ k ][ i ] ) - static_cast< int >( once.pictures[ k ][ i ] ) ) );
	}
	Check( worstSeconds == 0.0 && worstLevel <= 1 && thrice.settledAt == once.settledAt,
	       fmt( "  and the three-times run is the once run: seconds (worst %.3g off), pictures (worst %.0f level; tolerance 1), settled on frame %.0f",
	            worstSeconds, worstLevel, thrice.settledAt ) );
}

int runHandover()
{
	std::printf( "the clock as Resolume drives it: milliseconds from 88,113,550, each instant drawn once and three times\n\n" );
	handoverCheck( 320, 180, kFaultNone );
	const int cross  = failuresOf( [ & ] { handoverCheck( 320, 180, kFaultCrossClock ); } );
	const int repeat = failuresOf( [ & ] { handoverCheck( 320, 180, kFaultRepeatAdvance ); } );
	Negative( cross > 0, fmt( "the hand-over stepped across the two clocks fails %.0f assertion(s)", cross ) );
	Negative( repeat > 0, fmt( "a repeat draw advancing the clock fails %.0f assertion(s)", repeat ) );
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --glstate: the host's GL state as each plugin found it, after InitGL,
// after every draw and after DeInitGL; on a default host and on a dirty one
// (a program, a vertex array, an array buffer and an unpack buffer bound, a
// texture on every one of sixteen units, unit 2 active, blend and scissor on
// with their own function and box, a clear colour, a second read
// framebuffer, an unpack layout of its own). And the dirty host's picture
// must be the default host's: a blend, a scissor or an unpack layout left
// to reach the draw or the coat table's upload would show.
//---------------------------------------------------------------------------
struct GLSnapshot
{
	GLint viewport[ 4 ] = {}, scissorBox[ 4 ] = {};
	GLfloat clear[ 4 ]  = {};
	GLboolean blend = 0, depth = 0, cull = 0, scissor = 0;
	GLint blendFunc[ 4 ] = {}, blendEq[ 2 ] = {};
	GLint program = 0, vao = 0, arrayBuffer = 0, unpackBuffer = 0, drawFbo = 0, readFbo = 0;
	GLint unpack[ 4 ] = {};
	GLint active      = 0;
	GLint units[ 16 ] = {};

	static GLSnapshot Take()
	{
		GLSnapshot s;
		glGetIntegerv( GL_VIEWPORT, s.viewport );
		glGetIntegerv( GL_SCISSOR_BOX, s.scissorBox );
		glGetFloatv( GL_COLOR_CLEAR_VALUE, s.clear );
		s.blend   = glIsEnabled( GL_BLEND );
		s.depth   = glIsEnabled( GL_DEPTH_TEST );
		s.cull    = glIsEnabled( GL_CULL_FACE );
		s.scissor = glIsEnabled( GL_SCISSOR_TEST );
		glGetIntegerv( GL_BLEND_SRC_RGB, &s.blendFunc[ 0 ] );
		glGetIntegerv( GL_BLEND_DST_RGB, &s.blendFunc[ 1 ] );
		glGetIntegerv( GL_BLEND_SRC_ALPHA, &s.blendFunc[ 2 ] );
		glGetIntegerv( GL_BLEND_DST_ALPHA, &s.blendFunc[ 3 ] );
		glGetIntegerv( GL_BLEND_EQUATION_RGB, &s.blendEq[ 0 ] );
		glGetIntegerv( GL_BLEND_EQUATION_ALPHA, &s.blendEq[ 1 ] );
		glGetIntegerv( GL_CURRENT_PROGRAM, &s.program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &s.vao );
		glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &s.arrayBuffer );
		glGetIntegerv( GL_PIXEL_UNPACK_BUFFER_BINDING, &s.unpackBuffer );
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &s.drawFbo );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &s.readFbo );
		glGetIntegerv( GL_UNPACK_ALIGNMENT, &s.unpack[ 0 ] );
		glGetIntegerv( GL_UNPACK_ROW_LENGTH, &s.unpack[ 1 ] );
		glGetIntegerv( GL_UNPACK_SKIP_ROWS, &s.unpack[ 2 ] );
		glGetIntegerv( GL_UNPACK_SKIP_PIXELS, &s.unpack[ 3 ] );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &s.active );
		for( int u = 0; u < 16; ++u )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &s.units[ u ] );
		}
		glActiveTexture( static_cast< GLenum >( s.active ) );
		return s;
	}

	/// The items that differ, named.
	static std::vector< std::string > Diff( const GLSnapshot& a, const GLSnapshot& b )
	{
		std::vector< std::string > d;
		auto same = [ & ]( const void* x, const void* y, size_t n, const char* what ) {
			if( std::memcmp( x, y, n ) != 0 )
				d.push_back( what );
		};
		same( a.viewport, b.viewport, sizeof( a.viewport ), "viewport" );
		same( a.scissorBox, b.scissorBox, sizeof( a.scissorBox ), "scissor box" );
		same( a.clear, b.clear, sizeof( a.clear ), "clear colour" );
		same( &a.blend, &b.blend, 1, "blend" );
		same( &a.depth, &b.depth, 1, "depth test" );
		same( &a.cull, &b.cull, 1, "cull" );
		same( &a.scissor, &b.scissor, 1, "scissor test" );
		same( a.blendFunc, b.blendFunc, sizeof( a.blendFunc ), "blend function" );
		same( a.blendEq, b.blendEq, sizeof( a.blendEq ), "blend equation" );
		same( &a.program, &b.program, sizeof( GLint ), "program" );
		same( &a.vao, &b.vao, sizeof( GLint ), "vertex array" );
		same( &a.arrayBuffer, &b.arrayBuffer, sizeof( GLint ), "array buffer" );
		same( &a.unpackBuffer, &b.unpackBuffer, sizeof( GLint ), "unpack buffer" );
		same( &a.drawFbo, &b.drawFbo, sizeof( GLint ), "draw framebuffer" );
		same( &a.readFbo, &b.readFbo, sizeof( GLint ), "read framebuffer" );
		same( a.unpack, b.unpack, sizeof( a.unpack ), "unpack layout" );
		same( &a.active, &b.active, sizeof( GLint ), "active unit" );
		for( int u = 0; u < 16; ++u )
			if( a.units[ u ] != b.units[ u ] )
				d.push_back( "unit " + std::to_string( u ) );
		return d;
	}
};

/// What a dirty host leaves bound, and how to put the harness's own back.
struct DirtyHost
{
	GLuint program = 0, vao = 0, buffers[ 2 ] = {}, textures[ 16 ] = {}, readFbo = 0, readTexture = 0;

	void Make( int W, int H )
	{
		const char* vs = "#version 410 core\nvoid main(){ gl_Position = vec4( 0.0 ); }\n";
		const char* fs = "#version 410 core\nout vec4 c; void main(){ c = vec4( 1.0 ); }\n";
		GLuint v = glCreateShader( GL_VERTEX_SHADER ), f = glCreateShader( GL_FRAGMENT_SHADER );
		glShaderSource( v, 1, &vs, nullptr );
		glShaderSource( f, 1, &fs, nullptr );
		glCompileShader( v );
		glCompileShader( f );
		program = glCreateProgram();
		glAttachShader( program, v );
		glAttachShader( program, f );
		glLinkProgram( program );
		glDeleteShader( v );
		glDeleteShader( f );
		glGenVertexArrays( 1, &vao );
		glGenBuffers( 2, buffers );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, buffers[ 1 ] );
		glBufferData( GL_PIXEL_UNPACK_BUFFER, 16, nullptr, GL_STATIC_DRAW );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
		glGenTextures( 16, textures );
		for( int u = 0; u < 16; ++u )
		{
			glBindTexture( GL_TEXTURE_2D, textures[ u ] );
			glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, 4, 4, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
			glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		}
		glBindTexture( GL_TEXTURE_2D, 0 );
		readTexture = makeTexture( W, H, nullptr );
		glGenFramebuffers( 1, &readFbo );
		glBindFramebuffer( GL_FRAMEBUFFER, readFbo );
		glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, readTexture, 0 );
		glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	}

	/// Leave it all bound, as a careless host would. `target` stays the
	/// draw framebuffer and the viewport its size: those a host must set.
	void Apply()
	{
		glUseProgram( program );
		glBindVertexArray( vao );
		glBindBuffer( GL_ARRAY_BUFFER, buffers[ 0 ] );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, buffers[ 1 ] );
		for( int u = 0; u < 16; ++u )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
			glBindTexture( GL_TEXTURE_2D, textures[ u ] );
		}
		glActiveTexture( GL_TEXTURE2 );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, readFbo );
		glEnable( GL_BLEND );
		glBlendFuncSeparate( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE );
		glBlendEquationSeparate( GL_FUNC_ADD, GL_MAX );
		glEnable( GL_SCISSOR_TEST );
		glScissor( 3, 5, 17, 11 );
		glClearColor( 0.1f, 0.2f, 0.3f, 0.4f );
		glPixelStorei( GL_UNPACK_ALIGNMENT, 1 );
		glPixelStorei( GL_UNPACK_ROW_LENGTH, 3 );
		glPixelStorei( GL_UNPACK_SKIP_ROWS, 2 );
		glPixelStorei( GL_UNPACK_SKIP_PIXELS, 1 );
	}

	void Release()
	{
		glDeleteProgram( program );
		glDeleteVertexArrays( 1, &vao );
		glDeleteBuffers( 2, buffers );
		glDeleteTextures( 16, textures );
		glDeleteFramebuffers( 1, &readFbo );
		glDeleteTextures( 1, &readTexture );
	}
};

/// The host's default state, the harness's own: nothing bound but the target.
void defaultHost( GLuint targetFbo, int W, int H )
{
	glUseProgram( 0 );
	glBindVertexArray( 0 );
	glBindBuffer( GL_ARRAY_BUFFER, 0 );
	glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
	for( int u = 15; u >= 0; --u )
	{
		glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
		glBindTexture( GL_TEXTURE_2D, 0 );
	}
	glBindFramebuffer( GL_FRAMEBUFFER, targetFbo );
	glViewport( 0, 0, W, H );
	glDisable( GL_BLEND );
	glBlendFuncSeparate( GL_ONE, GL_ZERO, GL_ONE, GL_ZERO );
	glBlendEquationSeparate( GL_FUNC_ADD, GL_FUNC_ADD );
	glDisable( GL_SCISSOR_TEST );
	glScissor( 0, 0, W, H );
	glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
	glPixelStorei( GL_UNPACK_ALIGNMENT, 4 );
	glPixelStorei( GL_UNPACK_ROW_LENGTH, 0 );
	glPixelStorei( GL_UNPACK_SKIP_ROWS, 0 );
	glPixelStorei( GL_UNPACK_SKIP_PIXELS, 0 );
}

/// Read the target without disturbing what the snapshot compares.
Image readTarget( GLuint targetFbo, int W, int H )
{
	GLint read = 0, pack = 4;
	glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &read );
	glGetIntegerv( GL_PACK_ALIGNMENT, &pack );
	Image pixels( static_cast< size_t >( W ) * H * 4 );
	glBindFramebuffer( GL_READ_FRAMEBUFFER, targetFbo );
	glPixelStorei( GL_PACK_ALIGNMENT, 1 );
	glReadPixels( 0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data() );
	glPixelStorei( GL_PACK_ALIGNMENT, pack );
	glBindFramebuffer( GL_READ_FRAMEBUFFER, static_cast< GLuint >( read ) );
	return pixels;
}

/// One plugin through InitGL, `frames` draws and DeInitGL on one host.
/// Returns the items changed, summed over every call; the last picture in
/// `picture`, and each call's changes printed.
template< typename P >
int stateRun( P& plugin, bool dirty, int fault, const std::vector< FFGLTextureStruct* >& inputs, GLuint targetFbo, int W, int H, Image& picture,
              const std::function< void( P&, int ) >& before, const char* label )
{
	DirtyHost host;
	if( dirty )
		host.Make( W, H );
	defaultHost( targetFbo, W, H );
	if( dirty )
		host.Apply();
	plugin.SetFaultForTest( fault );

	int changed = 0;
	auto compare = [ & ]( const GLSnapshot& was, const std::string& when ) {
		const std::vector< std::string > d = GLSnapshot::Diff( was, GLSnapshot::Take() );
		changed += static_cast< int >( d.size() );
		if( !quiet && !d.empty() )
		{
			std::string list;
			for( const std::string& s : d )
				list += ( list.empty() ? "" : ", " ) + s;
			std::printf( "        %s, %s host, %s: %s\n", label, dirty ? "dirty" : "default", when.c_str(), list.c_str() );
		}
	};

	FFGLViewportStruct viewport = {};
	viewport.width              = static_cast< FFUInt32 >( W );
	viewport.height             = static_cast< FFUInt32 >( H );
	GLSnapshot was              = GLSnapshot::Take();
	const bool initialised      = plugin.InitGL( &viewport ) == FF_SUCCESS;
	compare( was, "InitGL" );
	if( initialised )
	{
		ProcessOpenGLStruct process = {};
		process.numInputTextures    = static_cast< FFUInt32 >( inputs.size() );
		process.inputTextures       = const_cast< FFGLTextureStruct** >( inputs.data() );
		process.HostFBO             = targetFbo;
		for( int k = 0; k < 4; ++k )
		{
			before( plugin, k );
			//The host clears its target to transparent black; done here
			//without touching the state compared.
			GLfloat clear[ 4 ];
			GLboolean scissor = glIsEnabled( GL_SCISSOR_TEST );
			glGetFloatv( GL_COLOR_CLEAR_VALUE, clear );
			glDisable( GL_SCISSOR_TEST );
			glClearColor( 0.0f, 0.0f, 0.0f, 0.0f );
			glClear( GL_COLOR_BUFFER_BIT );
			glClearColor( clear[ 0 ], clear[ 1 ], clear[ 2 ], clear[ 3 ] );
			if( scissor )
				glEnable( GL_SCISSOR_TEST );
			was = GLSnapshot::Take();
			plugin.ProcessOpenGL( &process );
			compare( was, "draw " + std::to_string( k + 1 ) );
		}
		picture = readTarget( targetFbo, W, H );
	}
	was = GLSnapshot::Take();
	plugin.DeInitGL();
	compare( was, "DeInitGL" );
	defaultHost( targetFbo, W, H );
	if( dirty )
		host.Release();
	return changed;
}

void glstateCheck( int W, int H, int fault )
{
	Target target;
	target.Init( W, H, false );
	const GLuint destTexture = makeTexture( W, H, premultiplied( stageCard( W, H ) ).data() );
	const GLuint srcTexture  = makeTexture( W, H, premultiplied( figureCard( W, H ) ).data() );
	FFGLTextureStruct dest = {}, src = {};
	for( FFGLTextureStruct* t : { &dest, &src } )
	{
		t->Width = t->HardwareWidth = static_cast< FFUInt32 >( W );
		t->Height = t->HardwareHeight = static_cast< FFUInt32 >( H );
	}
	dest.Handle = destTexture;
	src.Handle  = srcTexture;

	//SW Pepper with a coat whose thickness moves every frame, so the coat's
	//table is uploaded on every draw under the host's unpack state.
	const std::function< void( Pepper&, int ) > coat = []( Pepper& p, int k ) {
		setByName( p, Pepper::PT_COUNT, "Ripple", 0.0f );//no SetTime: the wall clock would move it
		setByName( p, Pepper::PT_COUNT, "Coating", static_cast< float >( CoatingKind::Aluminium ) );
		setByName( p, Pepper::PT_COUNT, "Coat Thickness", 0.3f + 0.1f * static_cast< float >( k ) );
	};
	const std::function< void( Feed&, int ) > none = []( Feed&, int ) {};
	Image pictures[ 2 ][ 2 ];
	int changed[ 2 ][ 2 ] = {};
	for( int dirty = 0; dirty < 2; ++dirty )
	{
		{
			Pepper plugin;
			plugin.SetClockScaleForTest( 1.0 );
			changed[ 0 ][ dirty ] = stateRun< Pepper >( plugin, dirty != 0, fault, { &dest, &src }, target.fbo, W, H, pictures[ 0 ][ dirty ], coat, "SW Pepper" );
		}
		{
			Feed plugin;
			changed[ 1 ][ dirty ] = stateRun< Feed >( plugin, dirty != 0, fault, { &src }, target.fbo, W, H, pictures[ 1 ][ dirty ], none, "SW Pepper Feed" );
		}
	}
	const char* names[ 2 ] = { "SW Pepper", "SW Pepper Feed" };
	for( int p = 0; p < 2; ++p )
	{
		Check( changed[ p ][ 0 ] == 0 && changed[ p ][ 1 ] == 0,
		       std::string( "  " ) + names[ p ] + fmt( ": the host's GL state as found after InitGL, four draws and DeInitGL (%.0f items changed on a default host, %.0f on a dirty one)", changed[ p ][ 0 ], changed[ p ][ 1 ] ) );
		const int differ = differingBytes( pictures[ p ][ 0 ], pictures[ p ][ 1 ] );
		Check( !pictures[ p ][ 0 ].empty() && differ == 0, std::string( "  " ) + names[ p ] + fmt( ": the dirty host's picture is the default host's (%.0f bytes differ)", differ ) );
	}
	glDeleteTextures( 1, &destTexture );
	glDeleteTextures( 1, &srcTexture );
	target.Release();
	while( glGetError() != GL_NO_ERROR )
	{
	}
}

int runGlstate()
{
	std::printf( "the host's GL state, as each plugin found it, through InitGL, draws and DeInitGL\n" );
	for( const auto& r : kRasters )
	{
		std::printf( "\n  %dx%d\n", r[ 0 ], r[ 1 ] );
		glstateCheck( r[ 0 ], r[ 1 ], kFaultNone );
		const int leaked = failuresOf( [ & ] { glstateCheck( r[ 0 ], r[ 1 ], kFaultLeaveBound ); } );
		Negative( leaked > 0, fmt( "without HostGLState (v0.1.0) fails %.0f assertion(s)", leaked ) );
	}
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --construct: the process's first constructors of both plugins, timed, and
// the disk untouched until InitGL. Arena 7.29 deinitialises one instance on
// another thread while it instantiates the next and deletes the SDK's
// prototype mid-instantiateGL behind a slow constructor. The log folder is
// put under a path with a quote and a space in it (PEPPER_LOG_DIR), which a
// shell command would have broken on. Run alone: it must be the first
// construction in the process.
//---------------------------------------------------------------------------
int runConstruct()
{
	std::printf( "the constructors: quick, and no disk until InitGL\n\n" );
	char base[] = "/tmp/pgtest-construct-XXXXXX";
	if( mkdtemp( base ) == nullptr )
	{
		Check( false, "a scratch folder" );
		return 1;
	}
	const std::string folder = std::string( base ) + "/Allan's logs/pepper";
	setenv( "PEPPER_LOG_DIR", folder.c_str(), 1 );
	auto exists = []( const std::string& path ) {
		struct stat st {};
		return ::stat( path.c_str(), &st ) == 0;
	};

	const auto t0  = std::chrono::steady_clock::now();
	Pepper* mixer  = new Pepper();
	const auto t1  = std::chrono::steady_clock::now();
	Feed* feed     = new Feed();
	const auto t2  = std::chrono::steady_clock::now();
	const double a = std::chrono::duration< double, std::micro >( t1 - t0 ).count();
	const double b = std::chrono::duration< double, std::micro >( t2 - t1 ).count();
	Check( a < 1000.0, fmt( "  SW Pepper's first constructor takes %.0f us (under 1 ms)", a ) );
	Check( b < 1000.0, fmt( "  SW Pepper Feed's first constructor takes %.0f us (under 1 ms)", b ) );
	const bool before = exists( std::string( base ) + "/Allan's logs" );
	Check( !before, "  no log folder after both constructors (the disk untouched)" );

	FFGLViewportStruct viewport = { 0, 0, 64, 36 };
	mixer->SetClockScaleForTest( 1.0 );
	const bool initialised = mixer->InitGL( &viewport ) == FF_SUCCESS;
	std::string log, found;
	if( exists( folder ) )
	{
		if( DIR* d = opendir( folder.c_str() ) )
		{
			while( dirent* e = readdir( d ) )
			{
				const std::string name = e->d_name;
				if( name.rfind( "pepper.", 0 ) == 0 && name.size() > 4 && name.substr( name.size() - 4 ) == ".log" )
				{
					std::ifstream in( folder + "/" + name );
					log.assign( std::istreambuf_iterator< char >( in ), std::istreambuf_iterator< char >() );
					found = name;
				}
			}
			closedir( d );
		}
	}
	Check( initialised && !found.empty() && log.find( "plugin loaded build=" ) != std::string::npos && log.find( "initialised" ) != std::string::npos,
	       "  after InitGL the log is under the quoted path, with the build line and InitGL's (" + ( found.empty() ? std::string( "none" ) : found ) + ")" );
	mixer->DeInitGL();
	delete mixer;
	delete feed;
	std::error_code ignored;
	std::filesystem::remove_all( base, ignored );
	return failures == 0 ? 0 : 1;
}

//---------------------------------------------------------------------------
// --set, strictly: a value is a number, all of it, or an option's element
// name. Anything else is refused, never read as 0.
//---------------------------------------------------------------------------
template< typename P >
bool applyOne( P& plugin, unsigned count, unsigned aboutFirst, const std::string& setting )
{
	const size_t equals = setting.find( '=' );
	if( equals == std::string::npos )
	{
		std::fprintf( stderr, "--set %s: expected Name=Value\n", setting.c_str() );
		return false;
	}
	const std::string name = setting.substr( 0, equals ), text = setting.substr( equals + 1 );
	for( unsigned id = 0; id < aboutFirst && id < count; ++id )
	{
		const char* declared = plugin.GetParamName( id );
		if( declared == nullptr || name != declared )
			continue;
		char* end         = nullptr;
		const float value = std::strtof( text.c_str(), &end );
		if( !text.empty() && end != nullptr && *end == '\0' && std::isfinite( value ) )
		{
			plugin.SetFloatParameter( id, value );
			return true;
		}
		if( plugin.GetParamType( id ) == FF_TYPE_OPTION )
			for( unsigned e = 0; e < plugin.GetNumParamElements( id ); ++e )
				if( text == plugin.GetParamElementName( id, e ) )
				{
					plugin.SetFloatParameter( id, static_cast< float >( e ) );
					return true;
				}
		std::fprintf( stderr, "--set %s: '%s' is not a number%s\n", setting.c_str(), text.c_str(),
		              plugin.GetParamType( id ) == FF_TYPE_OPTION ? " or one of the option's names (try --list)" : "" );
		return false;
	}
	std::fprintf( stderr, "--set %s: no parameter called '%s' (try --list)\n", setting.c_str(), name.c_str() );
	return false;
}

template< typename P >
bool applySettings( P& plugin, unsigned count, unsigned aboutFirst, const std::vector< std::string >& settings )
{
	for( const std::string& s : settings )
		if( !applyOne( plugin, count, aboutFirst, s ) )
			return false;
	return true;
}

//---------------------------------------------------------------------------
// --pipe: the fleet's frame format, with a second input, in relay's and
// lenticular's shape.
//
//   * stdin is DEST, inputTextures[0], the layer below. Output-sized.
//   * `--pipe-src PATH` is SRC, inputTextures[1], this layer. Raw RGBA,
//     top row first, at `--src-size` (default: the output size). A FIFO
//     will do. Without it the `--input-b` card is held.
//   * Every frame, in and out, is PREMULTIPLIED, as Resolume hands a mixer
//     its inputs and takes its output; frames are uploaded as they come.
//     (A held card is drawn straight and premultiplied on the way in.)
//
// Frame k is shown at k / --fps seconds (default 30), the clock the foil's
// ripple runs on. `--script` is the cue sheet: `frame Name value`, value in
// host units, '#' a comment; a STANDARD parameter ramps between keys, an
// option, boolean or event steps. Unknown names are refused before a frame
// is read. SIGPIPE is ignored: a closed stdout is exit 1.
//---------------------------------------------------------------------------
using Track = std::vector< std::pair< int, float > >;

std::map< std::string, Track > loadScript( const std::string& path, std::string& error )
{
	std::map< std::string, Track > tracks;
	std::ifstream file( path );
	if( !file )
	{
		error = "cannot open " + path;
		return tracks;
	}
	std::string line;
	int lineNumber = 0;
	while( std::getline( file, line ) )
	{
		++lineNumber;
		const size_t hash = line.find( '#' );
		if( hash != std::string::npos )
			line.erase( hash );
		std::istringstream in( line );
		int frame = 0;
		if( !( in >> frame ) )
			continue;
		std::vector< std::string > words;
		std::string word;
		while( in >> word )
			words.push_back( word );
		if( words.size() < 2 )
		{
			error = path + ":" + std::to_string( lineNumber ) + ": expected `frame Parameter Name value`";
			return {};
		}
		char* end         = nullptr;
		const float value = std::strtof( words.back().c_str(), &end );
		if( end == nullptr || *end != '\0' )
		{
			error = path + ":" + std::to_string( lineNumber ) + ": '" + words.back() + "' is not a number";
			return {};
		}
		words.pop_back();
		std::string name = words.front();
		for( size_t i = 1; i < words.size(); ++i )
			name += " " + words[ i ];
		tracks[ name ].emplace_back( frame, value );
	}
	for( auto& entry : tracks )
		std::sort( entry.second.begin(), entry.second.end() );
	return tracks;
}

float valueAt( const Track& track, int frame, bool ramps )
{
	if( track.empty() )
		return 0.0f;
	if( frame <= track.front().first )
		return track.front().second;
	if( frame >= track.back().first )
		return track.back().second;
	for( size_t i = 1; i < track.size(); ++i )
	{
		if( frame < track[ i ].first )
		{
			const auto& a = track[ i - 1 ];
			const auto& b = track[ i ];
			if( !ramps )
				return a.second;
			const float span = static_cast< float >( b.first - a.first );
			const float t    = span > 0.0f ? ( static_cast< float >( frame - a.first ) / span ) : 1.0f;
			return a.second + ( b.second - a.second ) * t;
		}
		if( frame == track[ i ].first )
			return track[ i ].second;
	}
	return track.back().second;
}

bool readFrame( int fd, Image& frame )
{
	size_t filled = 0;
	while( filled < frame.size() )
	{
		const ssize_t got = read( fd, frame.data() + filled, frame.size() - filled );
		if( got <= 0 )
			return false;
		filled += static_cast< size_t >( got );
	}
	return true;
}

bool writeAll( int fd, const Image& frame )
{
	size_t written = 0;
	while( written < frame.size() )
	{
		const ssize_t n = write( fd, frame.data() + written, frame.size() - written );
		if( n <= 0 )
			return false;
		written += static_cast< size_t >( n );
	}
	return true;
}

void flipRows( const Image& in, Image& out, int width, int height )
{
	const size_t row = static_cast< size_t >( width ) * 4;
	for( int y = 0; y < height; ++y )
		std::memcpy( out.data() + static_cast< size_t >( height - 1 - y ) * row, in.data() + static_cast< size_t >( y ) * row, row );
}

int runPipe( int width, int height, int srcWidth, int srcHeight, double fps, const std::string& scriptPath, const std::string& srcPath,
             const std::string& inputB, const std::vector< std::string >& settings )
{
	signal( SIGPIPE, SIG_IGN );
	MixRig rig;
	if( !rig.Init( width, height, InputSpec::Exact( width, height ), InputSpec::Exact( srcWidth, srcHeight ) ) )
		return 1;
	if( !applySettings( rig.plugin, Pepper::PT_COUNT, Pepper::PT_ABOUT_FIRST, settings ) )
		return 2;

	struct Automation
	{
		unsigned int id;
		bool ramps;
		Track track;
	};
	std::vector< Automation > automation;
	if( !scriptPath.empty() )
	{
		std::string error;
		const std::map< std::string, Track > tracks = loadScript( scriptPath, error );
		if( !error.empty() )
		{
			std::fprintf( stderr, "%s\n", error.c_str() );
			return 2;
		}
		for( const auto& entry : tracks )
		{
			bool found = false;
			for( unsigned int id = 0; id < Pepper::PT_ABOUT_FIRST; ++id )
			{
				const char* name = rig.plugin.GetParamName( id );
				if( name != nullptr && entry.first == name )
				{
					const unsigned int type = rig.plugin.GetParamType( id );
					const bool ramps        = type == FF_TYPE_STANDARD || type == FF_TYPE_RED || type == FF_TYPE_GREEN || type == FF_TYPE_BLUE;
					automation.push_back( { id, ramps, entry.second } );
					found = true;
					break;
				}
			}
			if( !found )
			{
				std::fprintf( stderr, "script names '%s', which is not a parameter (try --list)\n", entry.first.c_str() );
				return 2;
			}
		}
	}

	int srcFd = -1;
	if( !srcPath.empty() )
	{
		srcFd = open( srcPath.c_str(), O_RDONLY );
		if( srcFd < 0 )
		{
			std::fprintf( stderr, "cannot open --pipe-src %s\n", srcPath.c_str() );
			return 2;
		}
	}
	else
		rig.UploadSrc( generate( inputB, srcWidth, srcHeight ) );

	Image destIn( static_cast< size_t >( width ) * height * 4 ), destUp( destIn.size() );
	Image srcIn( static_cast< size_t >( srcWidth ) * srcHeight * 4 ), srcUp( srcIn.size() );
	Image out( destIn.size() );
	int index  = 0;
	int result = 0;
	for( ;; ++index )
	{
		if( !readFrame( STDIN_FILENO, destIn ) )
			break;
		if( srcFd >= 0 )
		{
			if( !readFrame( srcFd, srcIn ) )
				break;
			flipRows( srcIn, srcUp, srcWidth, srcHeight );
			rig.UploadSrcRaw( srcUp );
		}
		flipRows( destIn, destUp, width, height );
		rig.UploadDestRaw( destUp );
		for( const Automation& track : automation )
			rig.plugin.SetFloatParameter( track.id, valueAt( track.track, index, track.ramps ) );
		rig.seconds = index / fps;
		if( !rig.Render() )
		{
			std::fprintf( stderr, "ProcessOpenGL failed at frame %d\n", index );
			result = 1;
			break;
		}
		flipRows( rig.Pixels(), out, width, height );
		if( !writeAll( STDOUT_FILENO, out ) )
		{
			std::fprintf( stderr, "pgtest --pipe: stdout closed at frame %d\n", index );
			result = 1;
			break;
		}
	}
	if( srcFd >= 0 )
		close( srcFd );
	std::fprintf( stderr, "pgtest --pipe: %d frames\n", index );
	return result;
}

//---------------------------------------------------------------------------
void usage()
{
	std::printf(
		"pgtest -- render and measure SW Pepper (FFGL mixer) and SW Pepper Feed (effect)\n"
		"\n"
		"  --out PATH        render through the plugin (default pepper.png)\n"
		"  --plugin NAME     pepper (default) or feed, for --out, --list and --set\n"
		"  --input-a NAME    the mixer's DEST card, the stage behind the glass (default stage)\n"
		"  --input-b NAME    the mixer's SRC card, the hidden screen; the feed's input (default figure)\n"
		"                    %s\n"
		"  --src-size WxH    Src's size (default: the output size)\n"
		"  --size WxH        picture size (default 1280x720)\n"
		"  --time SECONDS    the host clock for --out (the foil's ripple), default 0\n"
		"  --set \"Name=V\"    a parameter by display name, in host units, or an option by its\n"
		"                    element name (\"Rig=Pyramid\"). Repeatable. Unparsable values are refused.\n"
		"  --list            every parameter, its kind, default and range\n"
		"  --names --mixer --additive --energy --fresnel --double --coating --falloff\n"
		"  --polarised --geometry --ripple --opacity --pyramid --feed --mutation\n"
		"  --alpha --handover --glstate --construct\n"
		"                    the checks (see the top of tools/pgtest/main.cpp)\n"
		"  --repeat N        draw every frame N times at the same host time, as Resolume does\n"
		"  --host-clock U    s (default) or ms: ms sends the mixer time as Resolume does, milliseconds\n"
		"                    from 88,113,550 with the unit left to the plugin's vote (a synthetic wall clock)\n"
		"  --bench           ms/frame at 720p, 1080p and 4K (--frames N, default 30)\n"
		"  --pipe            raw RGBA Dest frames on stdin, raw RGBA frames on stdout, premultiplied\n"
		"                    both ways, as Resolume hands and takes them\n"
		"  --pipe-src PATH   raw RGBA Src frames for --pipe (a file or FIFO), premultiplied; default:\n"
		"                    --input-b, held\n"
		"  --fps N           --pipe's frame rate, for the clock (default 30)\n"
		"  --script PATH     cues for --pipe: 'frame Name value'; standard parameters ramp, the rest step\n"
		"  --help\n",
		kCardNames );
}

bool parseSize( const std::string& text, int& w, int& h )
{
	const size_t x = text.find( 'x' );
	if( x == std::string::npos )
		return false;
	char* end = nullptr;
	w         = static_cast< int >( std::strtol( text.substr( 0, x ).c_str(), &end, 10 ) );
	if( end == nullptr || *end != '\0' )
		return false;
	h = static_cast< int >( std::strtol( text.substr( x + 1 ).c_str(), &end, 10 ) );
	return end != nullptr && *end == '\0' && w > 0 && h > 0;
}
} // namespace

int main( int argc, char** argv )
{
	std::string outPath = "pepper.png";
	std::string inputA = "stage", inputB = "figure", plugin = "pepper";
	int width = 1280, height = 720, srcWidth = 0, srcHeight = 0, frames = 0;
	double seconds = 0.0, fps = 30.0;
	bool wantList = false, wantBench = false, wantPipe = false;
	std::string scriptPath, srcPath, check;
	std::vector< std::string > settings;
	static const char* checks[] = { "--names", "--mixer", "--additive", "--energy", "--fresnel", "--double", "--coating", "--falloff", "--polarised", "--geometry",
		                            "--ripple", "--opacity", "--pyramid", "--feed", "--mutation", "--alpha", "--handover",
		                            "--glstate", "--construct" };

	for( int i = 1; i < argc; ++i )
	{
		const std::string argument = argv[ i ];
		const bool hasNext         = i + 1 < argc;
		bool isCheck               = false;
		for( const char* c : checks )
			isCheck = isCheck || argument == c;
		if( argument == "--help" )
		{
			usage();
			return 0;
		}
		else if( isCheck )
			check = argument;
		else if( argument == "--out" && hasNext )
			outPath = argv[ ++i ];
		else if( argument == "--plugin" && hasNext )
		{
			plugin = argv[ ++i ];
			if( plugin != "pepper" && plugin != "feed" )
			{
				std::fprintf( stderr, "--plugin is pepper or feed\n" );
				return 2;
			}
		}
		else if( ( argument == "--input-a" || argument == "--input-b" ) && hasNext )
		{
			const std::string name = argv[ ++i ];
			if( !isCard( name ) )
			{
				std::fprintf( stderr, "%s: no card called '%s' (%s)\n", argument.c_str(), name.c_str(), kCardNames );
				return 2;
			}
			( argument == "--input-a" ? inputA : inputB ) = name;
		}
		else if( ( argument == "--size" || argument == "--src-size" ) && hasNext )
		{
			if( !parseSize( argv[ ++i ], argument == "--size" ? width : srcWidth, argument == "--size" ? height : srcHeight ) )
			{
				std::fprintf( stderr, "%s wants a positive WxH\n", argument.c_str() );
				return 2;
			}
		}
		else if( ( argument == "--time" || argument == "--fps" || argument == "--frames" ) && hasNext )
		{
			char* end          = nullptr;
			const double value = std::strtod( argv[ ++i ], &end );
			if( end == nullptr || *end != '\0' || !std::isfinite( value ) || ( argument != "--time" && value <= 0.0 ) )
			{
				std::fprintf( stderr, "%s wants a number\n", argument.c_str() );
				return 2;
			}
			if( argument == "--time" )
				seconds = value;
			else if( argument == "--fps" )
				fps = value;
			else
				frames = static_cast< int >( value );
		}
		else if( argument == "--set" && hasNext )
			settings.push_back( argv[ ++i ] );
		else if( argument == "--repeat" && hasNext )
		{
			char* end       = nullptr;
			const long many = std::strtol( argv[ ++i ], &end, 10 );
			if( end == nullptr || *end != '\0' || many < 1 || many > 16 )
			{
				std::fprintf( stderr, "--repeat wants 1 to 16\n" );
				return 2;
			}
			gRepeat = static_cast< int >( many );
		}
		else if( argument == "--host-clock" && hasNext )
		{
			const std::string unit = argv[ ++i ];
			if( unit != "s" && unit != "ms" )
			{
				std::fprintf( stderr, "--host-clock is s or ms\n" );
				return 2;
			}
			gHostMillis = unit == "ms";
		}
		else if( argument == "--list" )
			wantList = true;
		else if( argument == "--bench" )
			wantBench = true;
		else if( argument == "--pipe" )
			wantPipe = true;
		else if( argument == "--pipe-src" && hasNext )
			srcPath = argv[ ++i ];
		else if( argument == "--script" && hasNext )
			scriptPath = argv[ ++i ];
		else
		{
			std::fprintf( stderr, "unknown argument: %s\n", argument.c_str() );
			usage();
			return 2;
		}
	}
	if( srcWidth == 0 )
	{
		srcWidth  = width;
		srcHeight = height;
	}

	if( wantList )
		return runList( plugin == "feed" );
	if( check == "--names" )
		return runNames();

	CGLContextObj context = createContext();
	if( context == nullptr )
	{
		std::fprintf( stderr, "could not create an OpenGL context\n" );
		return 1;
	}

	int result = 0;
	if( check == "--mixer" )
		result = runMixer();
	else if( check == "--additive" )
		result = runAdditive();
	else if( check == "--energy" )
		result = runEnergy();
	else if( check == "--fresnel" )
		result = runFresnel();
	else if( check == "--double" )
		result = runDouble();
	else if( check == "--coating" )
		result = runCoating();
	else if( check == "--falloff" )
		result = runFalloff();
	else if( check == "--polarised" )
		result = runPolarised();
	else if( check == "--geometry" )
		result = runGeometry();
	else if( check == "--ripple" )
		result = runRipple();
	else if( check == "--opacity" )
		result = runOpacity();
	else if( check == "--pyramid" )
		result = runPyramid();
	else if( check == "--feed" )
		result = runFeed();
	else if( check == "--mutation" )
		result = runMutation();
	else if( check == "--alpha" )
		result = runAlpha();
	else if( check == "--handover" )
		result = runHandover();
	else if( check == "--glstate" )
		result = runGlstate();
	else if( check == "--construct" )
		result = runConstruct();
	else if( wantBench )
		result = runBench( frames > 0 ? frames : 30 );
	else if( wantPipe )
		result = runPipe( width, height, srcWidth, srcHeight, fps, scriptPath, srcPath, inputB, settings );
	else if( plugin == "feed" )
	{
		FeedRig rig;
		if( !rig.Init( width, height, InputSpec::Exact( srcWidth, srcHeight ) ) )
			return 1;
		rig.Upload( generate( inputB, srcWidth, srcHeight ) );
		if( !applySettings( rig.plugin, Feed::PT_COUNT, Feed::PT_ABOUT_FIRST, settings ) )
			return 2;
		if( !rig.Render() || !writePng( outPath, width, height, rig.out.Pixels() ) )
		{
			std::fprintf( stderr, "could not render or write %s\n", outPath.c_str() );
			return 1;
		}
		std::printf( "wrote %s\n", outPath.c_str() );
	}
	else
	{
		MixRig rig;
		if( !rig.Init( width, height, InputSpec::Exact( width, height ), InputSpec::Exact( srcWidth, srcHeight ) ) )
			return 1;
		rig.UploadDest( generate( inputA, width, height ) );
		rig.UploadSrc( generate( inputB, srcWidth, srcHeight ) );
		if( !applySettings( rig.plugin, Pepper::PT_COUNT, Pepper::PT_ABOUT_FIRST, settings ) )
			return 2;
		rig.seconds = seconds;
		if( !rig.Render() || !writePng( outPath, width, height, rig.Pixels() ) )
		{
			std::fprintf( stderr, "could not render or write %s\n", outPath.c_str() );
			return 1;
		}
		std::printf( "wrote %s\n", outPath.c_str() );
	}

	CGLSetCurrentContext( nullptr );
	CGLDestroyContext( context );
	if( result != 0 )
		std::printf( "\n%d check(s) FAILED\n", failures > 0 ? failures : result );
	return result;
}
