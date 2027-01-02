require 'test_helper'

class Interp2dTest < GSL::TestCase

  def setup
    x_samples =(-20..20).map(&:to_f).to_a
    y_samples = (-20..20).map(&:to_f).to_a
    z_samples = []
    x_samples.each do |x|
      y_samples.each do |y|
        z_samples << saddle(x,y) 
      end
    end

    @x_array = GSL::Vector.alloc(x_samples)
    @y_array = GSL::Vector.alloc(y_samples)
    @z_array = GSL::Vector.alloc(z_samples)

    tolerance = 0.05 # 5% inaccuracy is tolerated in tests below

    
    @i2d_bicubic = GSL::Interp2d.alloc(GSL::Interp2d::BICUBIC,
      @x_array, @y_array, @z_array)

    @i2d_bilinear = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR,
      @x_array, @y_array, @z_array)
  end

  def saddle(x,y)
    x*x - y*y
  end

  def test_constants
    assert_equal 0, GSL::Interp2d::BICUBIC
    assert_equal 1, GSL::Interp2d::BILINEAR
  end

  def test_alloc_alternate_arg_construct
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BICUBIC, 10, 10)

    assert_equal GSL::Interp2d, i2d.class
  end

  def test_alloc
    assert_equal GSL::Interp2d, @i2d_bicubic.class
    assert_equal GSL::Interp2d, @i2d_bilinear.class
  end

  def test_alloc_init
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BICUBIC, @x_array.size, @y_array.size)
    i2d.init(@x_array, @y_array, @z_array)

    assert_equal GSL::Interp2d, i2d.class
  end

  def test_info
    str = <<-EOF
Class:      GSL::Interp2d
SuperClass: GSL::Object
Type:       bilinear
xmin:       -20.000000
xmax:       20.000000
ymin:       -20.000000
ymax:       20.000000
xsize:       41
ysize:       41
    EOF
    assert_equal str, @i2d_bilinear.info
  end

  def test_use_case_saddle_interpolation
    tolerance = 0.05 # 5% inaccuracy is tolerated in tests below
    interpolator_type = GSL::Interp2d::BICUBIC

    i2d = GSL::Interp2d.alloc(interpolator_type, @x_array, @y_array, @z_array)

    # confirm that the fit passes very close to the sampled data points
    @x_array.each do |x|
      @y_array.each do |y|
        expected_z = saddle(x,y)
        z = i2d.eval(@x_array, @y_array, @z_array, x, y)
        error = (z - expected_z).abs
        max_error = (expected_z.abs)*tolerance
        if max_error == 0
          max_error = tolerance
        end
        refute error > max_error, "error @ sample #{x},#{y} z: #{z} expected_z: #{expected_z}"
      end
    end

    interstitial_x_values = @x_array.to_a.first(@x_array.size-1).map {|v| v+ 0.5}
    interstitial_y_values = @y_array.to_a.first(@y_array.size-1).map {|v| v+ 0.3}

    # confirm that interstitial values are interpolated accurately 
    interstitial_x_values.each do |x|
      interstitial_y_values.each do |y|
        expected_z = saddle(x,y)
        z = i2d.eval(@x_array, @y_array, @z_array, x,y)
        error = (z - expected_z).abs
        max_error = (expected_z.abs)*tolerance
        if max_error == 0
          max_error = tolerance
        end
        refute error > max_error, "error @ interstitial #{x},#{y}"
      end
    end
  end

  def test_alloc_rejects_mismatched_z_length
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0)
    short_z = GSL::Vector.alloc(Array.new(8, 0.0))
    long_z = GSL::Vector.alloc(Array.new(10, 0.0))
    assert_raise(ArgumentError) { GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, short_z) }
    assert_raise(ArgumentError) { GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, long_z) }
  end

  def test_init_rejects_mismatched_lengths
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, 3, 3)
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0)
    z = GSL::Vector.alloc(Array.new(9) { |i| i.to_f })
    assert_raise(ArgumentError) { i2d.init(GSL::Vector.alloc(0.0, 1.0), y, z) }
    assert_raise(ArgumentError) { i2d.init(x, GSL::Vector.alloc(0.0, 1.0), z) }
    assert_raise(ArgumentError) { i2d.init(GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0), y, z) }
    assert_raise(ArgumentError) { i2d.init(x, y, GSL::Vector.alloc(Array.new(8, 0.0))) }
    assert_raise(ArgumentError) { i2d.init(x, y, GSL::Vector.alloc(Array.new(10, 0.0))) }
  end

  def test_init_accepts_matching_lengths
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, 3, 3)
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0)
    z = GSL::Vector.alloc(Array.new(9) { |i| i.to_f })
    i2d.init(x, y, z)
    assert_rel 4.0, i2d.eval(x, y, z, 1.0, 1.0), 1e-12, 'bilinear center'
  end

  def test_alloc_and_init_accept_rectangular_grid
    x = GSL::Vector.alloc(0.0, 1.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0)
    z = GSL::Vector.alloc(Array.new(8) { |i| i.to_f })
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, z)
    assert_match(/^xsize:\s+2$/, i2d.info)
    assert_match(/^ysize:\s+4$/, i2d.info)
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, 2, 4)
    i2d.init(x, y, z)
    assert_match(/^xsize:\s+2$/, i2d.info)
    assert_match(/^ysize:\s+4$/, i2d.info)
  end

  def test_rejects_mismatched_rectangular_grid
    x = GSL::Vector.alloc(0.0, 1.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0)
    z = GSL::Vector.alloc(Array.new(8) { |i| i.to_f })
    assert_raise(ArgumentError) do
      GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, GSL::Vector.alloc(Array.new(6, 0.0)))
    end
    assert_raise(ArgumentError) do
      GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, GSL::Vector.alloc(Array.new(9, 0.0)))
    end
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, 2, 4)
    assert_raise(ArgumentError) { i2d.init(y, x, z) }
    assert_raise(ArgumentError) do
      i2d.init(x, y, GSL::Vector.alloc(Array.new(7, 0.0)))
    end
    assert_raise(ArgumentError) do
      i2d.init(x, GSL::Vector.alloc(0.0, 1.0, 2.0, 3.0, 4.0),
               GSL::Vector.alloc(Array.new(10, 0.0)))
    end
  end

  def test_rejects_non_contiguous_vectors
    base = GSL::Vector.alloc(*(0..8).map(&:to_f))
    strided3 = base.subvector(0, 2, 3)
    long_base = GSL::Vector.alloc(*(0..17).map(&:to_f))
    strided9 = long_base.subvector(0, 2, 9)
    x = GSL::Vector.alloc(0.0, 1.0, 2.0)
    y = GSL::Vector.alloc(0.0, 1.0, 2.0)
    z = GSL::Vector.alloc(Array.new(9) { |i| i.to_f })
    assert_raise(ArgumentError) { GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, strided3, y, z) }
    assert_raise(ArgumentError) { GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, strided3, z) }
    assert_raise(ArgumentError) { GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, x, y, strided9) }
    i2d = GSL::Interp2d.alloc(GSL::Interp2d::BILINEAR, 3, 3)
    assert_raise(ArgumentError) { i2d.init(strided3, y, z) }
    assert_raise(ArgumentError) { i2d.init(x, strided3, z) }
    assert_raise(ArgumentError) { i2d.init(x, y, strided9) }
  end
end if GSL::GSL_VERSION >= '2.0'