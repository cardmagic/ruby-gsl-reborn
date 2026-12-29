require 'test_helper'
require 'tmpdir'

# The Vector/Matrix/Block/Histogram fscanf/fread/fprintf/fwrite family opens
# a path string with fopen and then calls into GSL. When GSL fails, the
# error handler raises from inside that call (rb_raise longjmps), so an
# fclose placed after the call is skipped and every failed call leaks its
# FILE handle. The fix wraps each GSL I/O call in rb_ensure with
# rb_gsl_io_close (ext/gsl_native/common.c). These tests trigger the raise
# path repeatedly and count open file descriptors, like the filescan_na
# error-path test.

class FileCloseOnErrorTest < GSL::TestCase
  ITERATIONS = 50

  def test_vector_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      v = GSL::Vector.alloc(4)
      assert_error_path_no_fd_leak { v.fscanf(name) }
    end
  end

  def test_vector_int_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      v = GSL::Vector::Int.alloc(4)
      assert_error_path_no_fd_leak { v.fscanf(name) }
    end
  end

  def test_matrix_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      m = GSL::Matrix.alloc(2, 2)
      assert_error_path_no_fd_leak { m.fscanf(name) }
    end
  end

  def test_block_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      b = GSL::Block.alloc(3)
      assert_error_path_no_fd_leak { b.fscanf(name) }
    end
  end

  def test_histogram_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      h = GSL::Histogram.alloc(4, [0.0, 4.0])
      assert_error_path_no_fd_leak { h.fscanf(name) }
    end
  end

  def test_vector_complex_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      vc = GSL::Vector::Complex.alloc(4)
      assert_error_path_no_fd_leak { vc.fscanf(name) }
    end
  end

  def test_vector_fread_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'trunc.dat')
      # Two doubles where four are required: the short read makes
      # gsl_vector_fread fail after the file is open.
      File.open(name, 'wb') { |f| f.write([1.0, 2.0].pack('G*')) }
      v = GSL::Vector.alloc(4)
      assert_error_path_no_fd_leak { v.fread(name) }
    end
  end

  def test_histogram_fread2_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'trunc.dat')
      # One double where the block of four bins plus the range needs more.
      File.open(name, 'wb') { |f| f.write([1.0].pack('G*')) }
      h = GSL::Histogram.alloc(4, [0.0, 4.0])
      assert_error_path_no_fd_leak { h.fread2(name) }
    end
  end

  def test_vector_fprintf_type_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'out.dat')
      v = GSL::Vector.alloc(4)
      # The format argument is type-checked after the file is opened, so a
      # non-string format raises before any fclose could run.
      assert_error_path_no_fd_leak(TypeError) { v.fprintf(name, 42) }
    end
  end

  def test_matrix_fprintf_type_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'out.dat')
      m = GSL::Matrix.alloc(2, 2)
      assert_error_path_no_fd_leak(TypeError) { m.fprintf(name, 42) }
    end
  end

  def test_histogram_fprintf_type_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'out.dat')
      h = GSL::Histogram.alloc(4, [0.0, 4.0])
      # Histogram#fprintf takes two format arguments (x and y ranges).
      assert_error_path_no_fd_leak(TypeError) { h.fprintf(name, 42, 42) }
    end
  end

  def test_matrix_complex_fscanf_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      mc = GSL::Matrix::Complex.alloc(2, 2)
      assert_error_path_no_fd_leak { mc.fscanf(name) }
    end
  end

  def test_block_fprintf_type_error_does_not_leak_fds
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'out.dat')
      b = GSL::Block.alloc(3)
      # The format argument is type-checked after the file is opened.
      assert_error_path_no_fd_leak(TypeError) { b.fprintf(name, 42) }
    end
  end

  # A Ruby File passed to these methods is borrowed (owned == 0): the GSL
  # call may still raise, but the ensure function must not fclose the
  # caller's stream, so its descriptor is still open afterwards.
  def test_borrowed_file_is_not_closed_on_error
    Dir.mktmpdir do |dir|
      name = File.join(dir, 'bad.dat')
      File.write(name, "not a number\n")
      v = GSL::Vector.alloc(4)
      # Warm up so lazy loading cannot skew the descriptor count.
      assert_raise_kind_of(StandardError) { v.fscanf(name) }
      before = open_file_descriptors
      File.open(name, 'r') do |f|
        assert_raise_kind_of(StandardError) { v.fscanf(f) }
        assert_equal before + 1, open_file_descriptors,
                     'borrowed File descriptor was closed on the error path'
      end
      assert_equal before, open_file_descriptors
    end
  end

  private

  # Asserts the call raises on every invocation and the open fd count is
  # unchanged. One failing call runs first so lazy loading cannot skew the
  # count, as in the filescan_na error-path test. GSL errors surface as
  # GSL::ERROR::* subclasses, so match by family (kind_of), not instance.
  def assert_error_path_no_fd_leak(error_class = StandardError, &call)
    assert_raise_kind_of(error_class, &call)
    before = open_file_descriptors
    ITERATIONS.times { assert_raise_kind_of(error_class, &call) }
    assert_equal before, open_file_descriptors,
                 'file descriptor leaked on the GSL error path'
  end

  def open_file_descriptors
    if Dir.exist?('/proc/self/fd')
      Dir.glob('/proc/self/fd/*').size
    else
      Dir.glob('/dev/fd/*').size
    end
  end
end
