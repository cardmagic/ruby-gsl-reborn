require 'test_helper'
require 'weakref'
require 'tmpdir'

# Views borrow memory from another object. The view must keep that object
# alive, or the garbage collector can free the memory while the view still
# points at it.
class GSLViewLifetimeTest < GSL::TestCase
  NTUPLE_PATH = File.join(Dir.tmpdir, "gsl_view_lifetime_#{Process.pid}.dat")

  CASES = {
    'Vector#subvector' => [-> { GSL::Vector.indgen(64) }, ->(o) { o.subvector(2, 8) }],
    'Vector#view' => [-> { GSL::Vector.indgen(64) }, ->(o) { o.view }],
    'Vector#matrix_view' => [-> { GSL::Vector.indgen(64) }, ->(o) { o.matrix_view(8, 8) }],
    'Matrix#row' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.row(3) }],
    'Matrix#col' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.col(3) }],
    'Matrix#diagonal' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.diagonal }],
    'Matrix#submatrix' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.submatrix(1, 1, 4, 4) }],
    'Matrix#subdiagonal' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.subdiagonal(1) }],
    'Vector::Int#subvector' => [-> { GSL::Vector::Int.indgen(64) }, ->(o) { o.subvector(2, 8) }],
    'Matrix::Int#row' => [-> { GSL::Matrix::Int.indgen(8, 8) }, ->(o) { o.row(3) }],
    'Vector::Complex#real' => [-> { GSL::Vector::Complex.alloc(64) }, ->(o) { o.real }],
    'Vector::Complex#imag' => [-> { GSL::Vector::Complex.alloc(64) }, ->(o) { o.imag }],
    'Vector::Complex#subvector' => [-> { GSL::Vector::Complex.alloc(64) }, ->(o) { o.subvector(2, 8) }],
    'Matrix::Complex#row' => [-> { GSL::Matrix::Complex.alloc(8, 8) }, ->(o) { o.row(3) }],
    'Histogram#range' => [-> { GSL::Histogram.alloc(64, [0.0, 64.0]) }, ->(o) { o.range }],
    'Histogram#bin' => [-> { GSL::Histogram.alloc(64, [0.0, 64.0]) }, ->(o) { o.bin }],
    'Vector#block' => [-> { GSL::Vector.indgen(64) }, ->(o) { o.block }],
    'Matrix#block' => [-> { GSL::Matrix.indgen(8, 8) }, ->(o) { o.block }],
    'BSpline.knots_uniform' => [-> { GSL::BSpline.alloc(4, 8) }, ->(o) { GSL::BSpline.knots_uniform(0.0, 1.0, o) }],
    'Ntuple#data' => [-> { GSL::Vector.indgen(4) }, ->(o) { GSL::Ntuple.create(NTUPLE_PATH, o).data }],
  }.freeze

  def teardown
    File.delete(NTUPLE_PATH) if File.exist?(NTUPLE_PATH)
  end

  # Block has no to_a, so read it element by element.
  def snapshot(view)
    view.is_a?(GSL::Block) ? Array.new(view.size) { |i| view[i] } : view.to_a
  end

  # Build the parent in its own frame so no local keeps it reachable.
  def build_view(make_parent, make_view)
    parent = make_parent.call
    view = make_view.call(parent)
    [view, WeakRef.new(parent), snapshot(view)]
  end

  def collect
    3.times do
      GC.start(full_mark: true, immediate_sweep: true)
      Array.new(32) { GSL::Vector.alloc(64).set_all(123.0) }
    end
  end

  CASES.each do |name, (make_parent, make_view)|
    define_method("test_#{name.downcase.gsub(/\W+/, '_')}_keeps_parent_alive") do
      view, parent_ref, expected = build_view(make_parent, make_view)
      collect
      assert parent_ref.weakref_alive?, "#{name}: parent was collected while the view was reachable"
      assert_equal expected, snapshot(view), "#{name}: view data changed after GC"
    end
  end

  def test_view_of_a_view_keeps_the_root_alive
    view, parent_ref, = build_view(-> { GSL::Vector.indgen(64) }, ->(o) { o.subvector(8, 32).subvector(2, 4) })
    collect
    assert parent_ref.weakref_alive?
    assert_equal [10.0, 11.0, 12.0, 13.0], view.to_a
  end

  def test_ntuple_data_has_one_entry_per_value
    assert_equal [0.0, 1.0, 2.0, 3.0], GSL::Ntuple.create(NTUPLE_PATH, GSL::Vector.indgen(4)).data.to_a
  end

  def test_ntuple_size_cannot_exceed_its_buffer
    assert_raises(ArgumentError) { GSL::Ntuple.create(NTUPLE_PATH, GSL::Vector.alloc(4), 5) }
  end
end
