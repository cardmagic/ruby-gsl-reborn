require 'test_helper'
require 'tmpdir'
require 'open3'
require 'rbconfig'

class StringInputTest < GSL::TestCase
  LONG = 'a' * 300

  def test_long_type_names_raise
    assert_raises(ArgumentError) { GSL::Interp.alloc(LONG, 10) }
    assert_raises(ArgumentError) { GSL::Interp2d.alloc(LONG, 4, 4) }
    assert_raises(ArgumentError) { GSL::Spline2d.alloc(LONG, 4, 4) }
    assert_raises(ArgumentError) { GSL::Min::FMinimizer.alloc(LONG) }
    assert_raises(ArgumentError) { GSL::MultiMin::FMinimizer.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::MultiMin::FdfMinimizer.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::MultiRoot::FSolver.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::MultiRoot::FdfSolver.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::Root::FSolver.alloc(LONG) }
    assert_raises(ArgumentError) { GSL::Root::FdfSolver.alloc(LONG) }
    assert_raises(ArgumentError) { GSL::Odeiv::Step.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::QRng.alloc(LONG, 2) }
    assert_raises(ArgumentError) { GSL::MultiFit::FdfSolver.alloc(LONG, 3, 2) }
  end

  def test_long_fit_types_raise
    x = GSL::Vector[1.0, 2, 3, 4]
    y = GSL::Vector[1.0, 2, 3, 4]
    assert_raises(ArgumentError) { GSL::MultiFit::FdfSolver.fit(x, y, 'a' * 600) }

    h = GSL::Histogram.alloc(5, [0.0, 5.0])
    h.increment(1.0)
    assert_raises(ArgumentError) { h.fit('exp' + LONG) }
  end

  def test_long_monte_type_raises
    f = GSL::Monte::Function.alloc(proc { |_x, _dim, _params| 1.0 }, 1)
    assert_raises(ArgumentError) do
      f.integrate(GSL::Vector[0.0], GSL::Vector[1.0], 100, GSL::Rng.alloc, LONG)
    end
  end

  def test_long_file_names_raise
    long_path = '/nonexistent/' + 'a' * 2000
    assert_raises(ArgumentError) { GSL::Histogram.alloc(long_path) }
    assert_raises(ArgumentError) { GSL::Vector.filescan(long_path) }
  end

  def test_short_type_names_still_resolve
    assert_equal 'brent', GSL::Root::FSolver.alloc('brent').name
    assert_equal 'bisection', GSL::Root::FSolver.alloc('bisection').name
    assert_equal 'newton', GSL::Root::FdfSolver.alloc('newton').name
    assert_equal 'brent', GSL::Min::FMinimizer.alloc('brent').name
    assert_equal 'hybrid', GSL::MultiRoot::FSolver.alloc('hybrid', 2).name
    assert_equal 'rk2', GSL::Odeiv::Step.alloc('rk2', 2).name
    assert_equal 'akima', GSL::Interp.alloc('akima', 10).name
  end

  def test_histogram_from_file_does_not_run_shell
    Dir.mktmpdir do |dir|
      Dir.chdir(dir) do
        name = 'bins;touch pwned'
        File.write(name, "0 1 2\n1 2 3\n2 3 4\n")
        h = GSL::Histogram.alloc(name)
        assert_equal 3, h.bins
        assert_in_delta 3.0, h.max, 1e-12
        assert_in_delta 3.0, h[1], 1e-12
        refute File.exist?('pwned'), 'file name was passed to a shell'
      end
    end
  end

  def test_histogram_from_empty_file_raises
    Dir.mktmpdir do |dir|
      path = File.join(dir, 'empty')
      File.write(path, '')
      assert_raises(ArgumentError) { GSL::Histogram.alloc(path) }
    end
  end

  def test_vector_filescan_skips_comments_without_shell
    [GSL::Vector, GSL::Vector::Int].each do |klass|
      Dir.mktmpdir do |dir|
        Dir.chdir(dir) do
          name = 'cols;touch pwned'
          File.write(name, "# header\n1 2\n3 4\n# note\n5 6\n")
          a, b = klass.filescan(name)
          assert_equal [1, 3, 5], a.to_a, klass.name
          assert_equal [2, 4, 6], b.to_a, klass.name
          refute File.exist?('pwned'), 'file name was passed to a shell'
        end
      end
    end
  end

  def test_vector_filescan_reads_long_lines
    [GSL::Vector, GSL::Vector::Int].each do |klass|
      Dir.mktmpdir do |dir|
        name = File.join(dir, 'wide.dat')
        File.write(name, "1 2\n3" + ' ' * 1100 + "4\n")
        a, b = klass.filescan(name)
        assert_equal [1, 3], a.to_a, klass.name
        assert_equal [2, 4], b.to_a, klass.name
      end
    end
  end

  def test_vector_filescan_rejects_short_rows
    [GSL::Vector, GSL::Vector::Int].each do |klass|
      Dir.mktmpdir do |dir|
        name = File.join(dir, 'short.dat')
        File.write(name, "1 2\n3\n")
        assert_raises(ArgumentError, klass.name) { klass.filescan(name) }
      end
    end
  end

  def test_vector_filescan_rejects_nul_bytes
    [GSL::Vector, GSL::Vector::Int].each do |klass|
      ["1 2\0\n3 4\n", "1 2\n3 4\0\n5 6\n"].each do |data|
        Dir.mktmpdir do |dir|
          name = File.join(dir, 'nul.dat')
          File.binwrite(name, data)
          assert_raises(ArgumentError, "#{klass} #{data.inspect}") { klass.filescan(name) }
        end
      end
    end
  end

  def test_complex_printf_rejects_unsafe_formats
    c = GSL::Complex.alloc(1.0, 2.0)
    ['%s', '%s%s%s%s', '%f %f', '%n', '%d', '%8.3Lf', 'no conversion', '%f' + ' ' * 40].each do |fmt|
      assert_raises(ArgumentError, fmt.inspect) { c.printf(fmt) }
    end
  end

  def test_complex_printf_accepts_one_float_conversion
    lib = File.expand_path('../../lib', __dir__)
    script = 'GSL::Complex.alloc(1.0, 2.0).printf("%6.2f%%"); GSL::Complex.alloc(1.0, 2.0).printf("x=%g")'
    out, status = Open3.capture2(RbConfig.ruby, '-I', lib, '-rgsl', '-e', script)
    assert status.success?, out
    assert_equal "  1.00%   2.00%\nx=1 x=2\n", out
  end
end
